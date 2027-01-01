// Each case has an isolated CTest working directory. Use small real OBJ/XML
// fixtures for exact expectations and the bundled demo for end-to-end startup.


static void triangleFixture()
{
    writeFile("tiny.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
}

static std::string entity(const std::string& tag, int x, const std::string& children = "",
                          int scale = 1, int angle = 0)
{
    const std::string color = "<color r='0.25' g='0.5' b='1'/>";
    return "<gameObject id='item" + std::to_string(x) + "'><transform><position x='" + std::to_string(x) +
        "' y='0' z='0'/><rotation x='0' y='0' z='" + std::to_string(angle) +
        "'/><scale x='" + std::to_string(scale) + "' y='1' z='1'/></transform><components>"
        "<meshRenderer model='tiny.obj'>" + color + "</meshRenderer>" +
        (tag == "light" ? "<light>" + color + "</light>" : "") +
        "</components><children>" + children + "</children></gameObject>";
}

struct SceneFixture
{
    std::vector<Model> lights, objects;
    XmlParser parser;
    void load(const std::string& xml)
    {
        triangleFixture();
        writeFile("fixture.xml", "<scene version='2'>" + xml + "</scene>");
        CHECK(parser.Init("fixture.xml", 0));
        parser.CreateModels(lights, objects);
        for (const auto* group : {&lights, &objects})
            for (const auto& model : *group)
            {
                const auto& meshes = RegressionAccess::meshes(model);
                CHECK(meshes.size() == 1 && meshes.front().indices.size() == 3);
                CHECK(model.color == glm::vec3(0.25f, 0.5f, 1));
            }
    }
    ~SceneFixture()
    {
        for (auto* group : {&lights, &objects})
            for (auto& model : *group) model.DeleteBuffers();
    }
};

static void sceneAssets()
{
    XmlParser parser;
    CHECK(parser.Init(asset("src/xml/scene.xml").c_str(), 0));
    int lights = 0, objects = 0, mapped = 0;
    for (const auto& node : parser.nodes)
    {
        CHECK(node.renderer);
        if (node.light) ++lights;
        else ++objects;
        const auto path = root / node.renderer->model;
        CHECK(fs::is_regular_file(path));
        Assimp::Importer importer;
        const auto* scene = importer.ReadFile(path.string(), aiProcess_Triangulate | aiProcess_GenNormals);
        CHECK(scene && scene->mRootNode && scene->mNumMeshes > 0);
        const std::string directory = node.renderer->texturePath;
        bool found = false;
        for (unsigned i = 0; i < scene->mNumMeshes; ++i)
        {
            const auto* mesh = scene->mMeshes[i];
            CHECK(mesh->HasNormals() && mesh->mNumFaces > 0);
            CHECK(mesh->mMaterialIndex < scene->mNumMaterials);
            const auto* material = scene->mMaterials[mesh->mMaterialIndex];
            for (unsigned j = 0; j < material->GetTextureCount(aiTextureType_DIFFUSE); ++j)
            {
                aiString name;
                CHECK(material->GetTexture(aiTextureType_DIFFUSE, j, &name) == AI_SUCCESS);
                int w, h, channels;
                auto file = root / directory / name.C_Str();
                CHECK(stbi_info(file.string().c_str(), &w, &h, &channels));
                CHECK(w > 0 && h > 0);
                found = true;
            }
        }
        if (!directory.empty()) { CHECK(found); ++mapped; }
    }
    CHECK(lights == 1 && objects == 3 && mapped == 2);
}

static void hierarchy()
{
    SceneFixture scene;
    scene.load(entity("light", -4) + entity("object", 10,
        entity("object", 2, entity("object", 3))) + entity("object", -7));
    CHECK(scene.lights.size() == 1 && scene.objects.size() == 4);
    CHECK(scene.lights[0].position.x == -4);
    const int expected[] = {10, 12, 15, -7};
    for (int i = 0; i < 4; ++i)
    {
        const auto& model = scene.objects[i];
        CHECK(model.position == glm::vec3(expected[i], 0, 0));
        CHECK(RegressionAccess::meshes(model).front().position == model.position);
    }
}

static void siblingIsolation()
{
    SceneFixture scene;
    scene.load(entity("object", 10, entity("object", 2, entity("object", 3)) + entity("object", 5)));
    CHECK(scene.objects.size() == 4);
    CHECK(scene.objects[0].position.x == 10 && scene.objects[1].position.x == 12);
    CHECK(scene.objects[2].position.x == 15);
    const auto actual = scene.objects[3].position;
    CHECK(actual == glm::vec3(15, 0, 0));
}

static void parentTransform()
{
    SceneFixture scene;
    scene.load(entity("object", 10, entity("object", 2), 3, 90));
    CHECK(scene.objects.size() == 2);
    const auto& child = scene.objects[1];
    const auto matrix = child.TransformMatrix();
    CHECK(glm::length(matrix[0] - glm::vec4(0, 3, 0, 0)) < 1e-4f);
    CHECK(glm::length(matrix[1] - glm::vec4(-1, 0, 0, 0)) < 1e-4f);
    CHECK(glm::length(child.position - glm::vec3(10, 6, 0)) < 1e-4f);
    scene.objects[0].position.x += 5;
    scene.objects[0].visible = false;
    scene.parser.Sync(scene.lights, scene.objects);
    CHECK(glm::length(child.position - glm::vec3(15, 6, 0)) < 1e-4f);
    CHECK(child.visible && !child.ancestorsVisible);
    scene.objects[0].visible = true;
    scene.parser.Sync(scene.lights, scene.objects);
    CHECK(child.ancestorsVisible);
}

static glm::mat4 drawnMatrix(Model& model, Shader& shader)
{
    shader.Use();
    shader.InitMatrices(glm::mat4(1), glm::mat4(1));
    model.Draw(shader.id);
    const auto location = glGetUniformLocation(shader.id, "model");
    CHECK(location >= 0);
    glm::mat4 result(0);
    glGetUniformfv(shader.id, location, glm::value_ptr(result));
    CHECK(glGetError() == GL_NO_ERROR);
    return result;
}

static void transforms()
{
    SceneFixture scene;
    scene.load(entity("object", 4, "", 3, 90));
    CHECK(scene.objects.size() == 1);
    Shader shader;
    objectShader(shader);
    auto matrix = drawnMatrix(scene.objects.front(), shader);
    CHECK(glm::length(matrix * glm::vec4(1, 0, 0, 1) - glm::vec4(4, 3, 0, 1)) < 1e-4f);
    CHECK(glm::length(matrix * glm::vec4(0, 1, 0, 0) - glm::vec4(-1, 0, 0, 0)) < 1e-4f);
    shader.Delete();
}

static void collisionRender()
{
    SceneFixture scene;
    scene.load(entity("object", 0, "", 4) + entity("object", 1, "", 2));
    CHECK(scene.objects.size() == 2);
    Shader shader;
    objectShader(shader);
    auto& first = scene.objects.front();
    CHECK(drawnMatrix(first, shader)[3].x == 0);
    std::vector<Mesh> meshes;
    CollisionManager::Uncollide(meshes, scene.objects);
    CHECK(first.position == glm::vec3(-2, 0, 0));
    const auto actual = glm::vec3(drawnMatrix(first, shader)[3]);
    shader.Delete();
    CHECK(actual == first.position);
}

static void materials()
{
    Shader s;
    objectShader(s);
    s.Use();
    auto uniform = [&](const char* name, glm::vec3 expected) {
        GLint location = glGetUniformLocation(s.id, name);
        CHECK(location >= 0);
        glm::vec3 actual;
        glGetUniformfv(s.id, location, glm::value_ptr(actual));
        CHECK(actual == expected);
    };
    for (float v : {0.25f, 0.75f})
    {
        glm::vec3 ambient(v, 0, 0), diffuse(0, v, 0), specular(0, 0, v);
        s.InitMaterial({1,2,3}, {1,1,1}, {4,5,6}, ambient, diffuse, specular, 32 * v);
        uniform("material.ambient", ambient);
        uniform("material.diffuse", diffuse);
        uniform("material.specular", specular);
        uniform("camPos", {4,5,6});
        uniform("lightPos", {1,2,3});
        GLint location = glGetUniformLocation(s.id, "material.shininess");
        CHECK(location >= 0);
        float exponent = 0;
        glGetUniformfv(s.id, location, &exponent);
        CHECK(exponent == 32 * v);
    }
    s.Delete();
}

static void ambientScene()
{
    for (const auto* source : {"src/shaders", "resources/textures"})
    {
        fs::create_directories(source);
        fs::copy(root / source, source, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    }
    fs::create_directories("src/xml");
    fs::create_directories("src/scripts");
    writeFile("src/scripts/scripts.txt", "");
    writeFile("src/xml/scene.xml", "<scene version='2'/>");
    World world;
    CHECK(world.Init(fs::absolute("isolated/Assets")));
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(world.modelLights.empty() && world.modelObjects.empty());
    RegressionAccess::frame(world);
    const auto program = RegressionAccess::program(world);
    for (const char* name : {"material.diffuse", "material.specular"})
    {
        const auto location = glGetUniformLocation(program, name);
        CHECK(location >= 0);
        glm::vec3 value;
        glGetUniformfv(program, location, glm::value_ptr(value));
        CHECK(value == glm::vec3(0));
    }
    world.End();
    CHECK(glGetError() == GL_NO_ERROR);
}

static void demoScene()
{
    // Do not write imgui.ini or fixtures to the checkout.
    for (const auto& source : {"src/shaders", "src/xml", "resources"})
    {
        fs::create_directories(source);
        fs::copy(root / source, source, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    }
    fs::create_directories("src/scripts");
    writeFile("src/scripts/scripts.txt", "hello.lua\n");
    writeFile("src/scripts/hello.lua",
        "function Init() engine.setCamera(0,0,0.25) end\n"
        R"(function Update(dt)
            engine.setCamera(0,0,0.5)
            assert(type(engine.keyDown(65)) == "boolean")
            assert(engine.pressed("jump") and engine.released("jump") and not engine.down("jump"))
            engine.set("mesh",1,"rotation",0,45,0)
            engine.set("model",1,"visible",false)
            engine.set("light",1,"color",0.5,1,0.25)
            engine.material("ambient",0.125,0.25,0.5)
        end)");
    World world;
    CHECK(world.Init(fs::absolute("isolated/Assets")));
    CHECK(RegressionAccess::eye(world).z == 0.25f);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(world.modelLights.size() == 1 && world.modelObjects.size() == 3);
    for (const auto* group : {&world.modelLights, &world.modelObjects})
        for (const auto& model : *group)
            CHECK(!RegressionAccess::meshes(model).empty());
    CHECK(world.modelLights[0].position == glm::vec3(-2, 2, -6));
    CHECK(world.modelObjects[2].rotation.x == -90);
    CHECK(world.modelObjects[2].scale == glm::vec3(0.1f));
    for (int i : {1, 2})
    {
        const auto& mesh = RegressionAccess::meshes(world.modelObjects[i]).front();
        CHECK(!mesh.textures.empty());
        const auto& map = mesh.textures.front();
        CHECK(map.type == "texture_diffuse");
        if (i == 1)
        {
            CHECK(RegressionAccess::mapID(mesh, 1));
            CHECK(RegressionAccess::mapID(mesh, 2));
        }
        CHECK(map.path == (i == 1 ? "resources/textures/backpack/diffuse.jpg" :
                                   "resources/textures/scimitar/diffuse.jpg"));
    }
    glEnable(GL_DEPTH_TEST);
    auto& input = WindowSystem::Input();
    input.Focus(true);
    input.Bind("jump", 'J');
    input.Button('J', true);
    input.Button('J', false);
    RegressionAccess::frame(world);
    CHECK(RegressionAccess::eye(world).z == 0.5f);
    CHECK(RegressionAccess::cube(world).rotation.y == 45 && !world.modelObjects[0].visible);
    const auto program = RegressionAccess::program(world);
    auto checkUniform = [&](const char* name, glm::vec3 expected) {
        const auto location = glGetUniformLocation(program, name);
        CHECK(location >= 0);
        glm::vec3 value;
        glGetUniformfv(program, location, glm::value_ptr(value));
        CHECK(value == expected);
    };
    checkUniform("lightColor", {0.5f, 1, 0.25f});
    checkUniform("material.ambient", {0.125f, 0.25f, 0.5f});
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(ImGui::GetDrawData() && ImGui::GetDrawData()->Valid);
    world.End();
    CHECK(!ImGui::GetCurrentContext());
}

static void meshMaterials()
{
    writeFile("pair.mtl", "newmtl red\nmap_Kd red.ppm\nmap_Ks red.ppm\nnewmtl blue\nmap_Kd blue.ppm\nmap_Ks ./red.ppm\n");
    writeFile("pair.obj", "mtllib pair.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\n"
              "o first\nusemtl red\nf 1 2 3\no second\nusemtl blue\nf 2 4 3\n");
    writeFile("red.ppm", "P6\n4 1\n255\nr00r00r00r00");
    writeFile("blue.ppm", "P6\n4 1\n255\n00b00b00b00b");
    Shader s;
    objectShader(s);
    s.Use();
    Model parent{}, model{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    model.Import(parent, "pair.obj", "./", glm::vec3(0), glm::vec3(0), glm::vec3(1), glm::vec3(1));
    const auto& meshes = RegressionAccess::meshes(model);
    CHECK(meshes.size() == 2);
    // Independent GL names must survive a model reload and teardown.
    GLuint names[2];
    glGenTextures(2, names);
    glBindTexture(GL_TEXTURE_2D, names[0]);
    CHECK(model.CreateTextures(names[0], s.id));
    const auto& first = meshes[0].textures;
    const auto& second = meshes[1].textures;
    CHECK(!first.empty() && !second.empty());
    CHECK(fs::path(first[0].path).filename() == "red.ppm");
    const bool correct = first.size() == 2 && second.size() == 2 &&
                         fs::path(second[0].path).filename() == "blue.ppm";
    for (const auto& mesh : meshes) CHECK(RegressionAccess::textured(mesh));
    CHECK(RegressionAccess::mapID(meshes[0],0) != RegressionAccess::mapID(meshes[1],0));
    s.InitMatrices(glm::mat4(1), glm::mat4(1));
    s.InitMaterial(glm::vec3(0,0,2),glm::vec3(1),glm::vec3(0,0,2),glm::vec3(1),glm::vec3(0),glm::vec3(0),1);
    glViewport(0,0,64,64);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    model.Draw(s.id);
    unsigned char red[4]{}, blue[4]{};
    glReadPixels(38,38,1,1,GL_RGBA,GL_UNSIGNED_BYTE,red);
    glReadPixels(58,58,1,1,GL_RGBA,GL_UNSIGNED_BYTE,blue);
    CHECK(red[0] == 'r' && red[2] == '0' && blue[0] == '0' && blue[2] == 'b');
    const auto oldRed = RegressionAccess::mapID(meshes[0],0);
    CHECK(RegressionAccess::mapID(meshes[1],1) == oldRed);
    const auto oldBlue = RegressionAccess::mapID(meshes[1],0);
    writeFile("red.ppm", "invalid");
    writeFile("blue.ppm", "invalid");
    CHECK(!model.CreateTextures(names[0], s.id));
    CHECK(!glIsTexture(oldRed) && !glIsTexture(oldBlue));
    for (const auto& mesh : meshes) CHECK(!RegressionAccess::textured(mesh));
    model.DeleteBuffers();
    model.DeleteTextures();
    CHECK(glIsTexture(names[0]));
    glDeleteTextures(2, names);
    s.Delete();
    CHECK(glIsTexture(names[0]) == GL_FALSE);
    CHECK(correct);
}
