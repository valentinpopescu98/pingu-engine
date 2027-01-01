static void projectFiles()
{
    fs::remove_all("project-test");
    const auto assets = fs::absolute("project-test/Assets");
    ProjectFiles files(assets);
    CHECK(files.Open({}));
    CHECK(!files.CreateFolder("..") && !files.CreateFolder("../outside"));
    CHECK(files.CreateFolder("Art files") && !files.CreateFolder("Art files"));
    CHECK(files.Open("Art files"));
    CHECK(files.CreateFolder("Models") && files.Open("Art files/Models"));
    CHECK(!files.Open("../outside") && !files.Open(fs::absolute(".")));
    writeFile("source.OBJ", "first");
    CHECK(files.Import("source.OBJ"));
    writeFile("source.OBJ", "second");
    CHECK(!files.Import("source.OBJ") && !files.Import("."));
    ProjectFiles reopened(assets);
    CHECK(reopened.Open("Art files/Models") && reopened.entries.size() == 1);
    fs::path file;
    std::string error;
    CHECK(reopened.Resolve("Art files/Models/source.OBJ", file, error));
    CHECK(ProjectFiles::Kind(file) == AssetKind::Geometry);
    CHECK(Utils::GetFileContents(file.string().c_str()) == "first");
    CHECK(!reopened.Resolve("../source.OBJ", file, error));
    CHECK(!reopened.Resolve(fs::absolute("source.OBJ"), file, error));
    CHECK(ProjectFiles::Kind("a.PNG") == AssetKind::Image && ProjectFiles::Kind("a.lua") == AssetKind::Other);
    std::error_code ec;
    fs::create_directory_symlink(fs::absolute("."), assets / "link", ec);
    if (!ec) CHECK(!files.Open("link") && !files.Resolve("link/source.OBJ", file, error));
}

void RegressionAccess::projectHud()
{
    fs::remove_all("project-ui");
    ProjectPanel project(fs::absolute("project-ui/Default/Assets"));
    triangleFixture();
    writeFile("green.ppm", std::string("P6\n1 1\n255\n") + std::string("\0\xff\0",3));
    writeFile("tree.xml", R"(<scene version="2"><gameObject id="item">
      <components><meshRenderer model="tiny.obj"/></components></gameObject></scene>)");
    XmlParser scene;
    CHECK(scene.Init("tree.xml", 0));
    HierarchyPanel hierarchy(scene);
    GuiDrawer::Init();
    GuiDrawer::Draw();
    auto frame = [&](float x, float y, bool down, const InputSnapshot& input = InputSnapshot{}) {
        auto& io = ImGui::GetIO();
        io.DisplaySize = {800,600};
        io.MousePos = {x,y};
        io.MouseDown[0] = down;
        io.DeltaTime = 1.f / 60;
        ImGui::NewFrame();
        GuiDrawer::BuildHud(nullptr, input, &hierarchy, &project);
        ImGui::Render();
    };
    auto click = [&](float x, float y) {
        frame(x,y,false);
        frame(x,y,true);
        frame(x,y,false);
    };
    frame(0,0,false);
    click(755,18);
    CHECK(project.scene.requested);
    project.scene.requested = false;
    click(560,18);
    click(145,134);
    click(680,18);
    auto* panel = ImGui::FindWindowByName("##Project");
    auto* inspector = ImGui::FindWindowByName("##Inspector");
    CHECK(project.open && panel && panel->Active && inspector && inspector->Active);
    CHECK(panel->Pos.y + panel->Size.y == 592);
    CHECK(inspector->Pos.y + inspector->Size.y < panel->Pos.y);
    InputSnapshot input;
    input.drops.push_back({10,10,{"tiny.obj"}});
    input.drops.push_back({320,520,{"green.ppm"}});
    frame(320,520,false,input);
    CHECK(project.files.entries.size() == 1);
    auto* list = panel->DC.ChildWindows[1];
    const float y = list->DC.CursorPosPrevLine.y + 9;
    frame(310,y,false);
    frame(310,y,true);
    frame(340,y,true);
    CHECK(ImGui::GetDragDropPayload() && ImGui::GetDragDropPayload()->IsDataType("PINGU_IMAGE"));
    frame(550,170,true);
    frame(550,170,false);
    CHECK(hierarchy.pending && hierarchy.pending->changes.assetPath == "green.ppm");
    CHECK(hierarchy.pending->changes.assetKind == AssetKind::Image);
    click(450,18);
    CHECK(GuiDrawer::PhotoMode() && !panel->Active);
    click(60,18);
    CHECK(panel->Active && inspector->Active);
    click(680,18);
    CHECK(!panel->Active && inspector->Active);
    GuiDrawer::End();
}

static void projectRendering()
{
    fs::remove_all("assets-test");
    ProjectFiles files(fs::absolute("assets-test/Assets"));
    CHECK(files.Open({}));
    triangleFixture();
    writeFile("green.ppm", std::string("P6\n1 1\n255\n") + std::string("\0\xff\0",3));
    writeFile("broken.png","broken");
    writeFile("broken.obj","broken");
    writeFile("shift.obj","v -1 -1 0\nv 0 -1 0\nv -1 0 0\nf 1 2 3\n");
    for (auto file : {"green.ppm","broken.png","broken.obj","shift.obj"}) CHECK(files.Import(file));
    writeFile("render.xml", R"(<scene version="2"><gameObject id="item">
      <components><meshRenderer model="tiny.obj"/></components></gameObject></scene>)");
    XmlParser scene;
    fs::create_directories("src/xml");
    fs::copy_file("render.xml", "src/xml/scene.xml", fs::copy_options::overwrite_existing);
    SceneStore store;
    CHECK(store.Open(scene,files,0));
    std::vector<Model> lights, objects;
    scene.CreateModels(lights,objects);
    ScriptingSystem scripts;
    ScriptingSystem::Frame frame;
    std::string error;
    auto assign = [&](AssetKind kind, const char* file, MapSlot slot = MapSlot::Diffuse) {
        SceneEdit edit{SceneEdit::Kind::Inspect, scene.generation, "item", {}};
        edit.changes.slot = slot;
        edit.changes.assetKind = kind;
        edit.changes.assetPath = file;
        return scene.Apply(edit,lights,objects,scripts,frame,error,&files);
    };
    Shader shader;
    CHECK(shader.Create(asset("src/shaders/light.vert").c_str(),asset("src/shaders/light.frag").c_str()));
    shader.Use();
    shader.InitMatrices(glm::mat4(1),glm::mat4(1));
    glViewport(0,0,64,64);
    glClearColor(0,0,0,1);
    auto sample = [&](int pos) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        objects[0].Draw(shader.id);
        unsigned char pixel[4]{};
        glReadPixels(pos,pos,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        CHECK(glGetError() == GL_NO_ERROR);
        return glm::ivec3(pixel[0],pixel[1],pixel[2]);
    };
    CHECK(sample(39) == glm::ivec3(255));
    CHECK(assign(AssetKind::Image,"green.ppm"));
    CHECK(!assign(AssetKind::Image,"broken.png") && !assign(AssetKind::Geometry,"green.ppm"));
    CHECK(sample(39) == glm::ivec3(0,255,0));
    CHECK(assign(AssetKind::Geometry,"shift.obj"));
    CHECK(!assign(AssetKind::Geometry,"broken.obj"));
    CHECK(sample(39) == glm::ivec3(0) && sample(7) == glm::ivec3(0,255,0));
    for (auto slot : {MapSlot::Specular, MapSlot::Normal, MapSlot::Height})
        CHECK(assign(AssetKind::Image,"green.ppm",slot));
    CHECK(store.Save(scene));
    objects[0].DeleteBuffers();
    objects.clear();
    CHECK(store.Open(scene,files,0));
    CHECK(scene.CreateModels(lights,objects,0,&files));
    CHECK(sample(39) == glm::ivec3(0) && sample(7) == glm::ivec3(0,255,0));
    for (const auto& path : scene.Find("item")->renderer->images) CHECK(path == "green.ppm");
    CHECK(assign(AssetKind::Geometry,"") && sample(39) == glm::ivec3(0,255,0));
    CHECK(assign(AssetKind::Image,"") && sample(39) == glm::ivec3(255));
    objects[0].DeleteBuffers();
    shader.Delete();
}
