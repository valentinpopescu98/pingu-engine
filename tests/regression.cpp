#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include "engine/World.h"
#include "engine/WindowSystem.h"
#include "imgui/imgui_internal.h"

namespace fs = std::filesystem;
static fs::path root;
static GLFWwindow* window = nullptr;

// Keep checks active under NDEBUG.
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error( \
    std::string(__FILE__) + ":" + std::to_string(__LINE__) + " failed: " #expr); } while (false)

struct RegressionAccess
{
    static GLuint mapID(const Mesh& mesh, size_t i) { return mesh.maps[i] ? mesh.maps[i]->id : 0; }
    static bool textured(const Mesh& mesh) { return mesh.hasTexture; }
    static const auto& pool(const ParticleSystem& p) { return p.particles; }
    static const auto& meshes(const Model& m) { return m.meshes; }
    static void bounds(Mesh& mesh, glm::vec3 lo, glm::vec3 hi)
    {
        mesh.vertices.resize(2);
        mesh.vertices[0].coords = lo;
        mesh.vertices[1].coords = hi;
        mesh.UpdateBounds();
    }
    static GLuint quad(const ParticleSystem& p) { return p.particleMesh.vao.id; }
    static auto hud(const ScriptingSystem* s = nullptr, const InputSnapshot& input = {}) { return GuiDrawer::BuildHud(s, input); }
    static GLuint program(const World& world) { return world.objectShader.id; }
    static const Mesh& cube(const World& world) { return world.meshObjects.front(); }
    static glm::vec3 eye(const World& world) { return world.camera.position; }
    static void frame(World& w)
    {
        w.BeforeUpdate();
        w.Update();
        w.AfterUpdate();
    }
    static void photoMode();
    static void hierarchyHud();
    static void projectHud();
    static void placement();
    static void undoScene();
    static bool ready(const ParticleSystem& p) { return p.buffersReady; }
};

static std::string asset(const char* name) { return (root / name).string(); }
static void writeFile(const char* name, const std::string& data)
{
    std::ofstream out(name, std::ios::binary);
    out << data;
    out.close();
    CHECK(out.good());
}

static void collisions()
{
    std::vector<Mesh> meshes;
    std::vector<Model> models;
    CollisionManager::Uncollide(meshes, models);
    meshes.resize(2);
    for (auto& m : meshes) m.scale = glm::vec3(2);
    meshes[1].position = glm::vec3(0);
    meshes[0].position = glm::vec3(-0.3f, 0.4f, 0);
    CollisionManager::Uncollide(meshes, models);
    CHECK(glm::length(meshes[0].position - glm::vec3(-1.2f, 1.6f, 0)) < 1e-5f);
    CHECK(meshes[1].position == glm::vec3(0));
    meshes[0].position = glm::vec3(0);
    CollisionManager::Uncollide(meshes, models);
    CHECK(meshes[0].position == glm::vec3(2, 0, 0));
    meshes.clear();
    models.resize(2);
    for (auto& m : models) m.scale = glm::vec3(2);
    models[0].position = glm::vec3(0, 0, -1);
    models[1].position = glm::vec3(0);
    CollisionManager::Uncollide(meshes, models);
    CHECK(models[0].position == glm::vec3(0, 0, -2));
    models.resize(1);
    meshes.resize(1);
    meshes[0].scale = glm::vec3(2);
    for (float distance : {1.f, 2.f, 5.f})
    {
        meshes[0].position = models[0].position + glm::vec3(0, distance, 0);
        CollisionManager::Uncollide(meshes, models);
        CHECK(meshes[0].position.y == (distance < 2 ? 2 : distance));
        CHECK(models[0].position == glm::vec3(0, 0, -2));
    }
}

static void camera()
{
    Engine::aspectRatio = 2;
    Camera camera;
    camera.Init(800, 400, glm::vec3(20, 0, 0), 90, 0.1f, 10);
    glm::mat4 view, projection;
    camera.UpdateMatrices(view, projection);
    CHECK(glm::length(glm::vec3(view * glm::vec4(camera.position, 1))) < 1e-5f);
    CHECK(std::abs(projection[0][0] - 0.5f) < 1e-5f);
    Mesh mesh{};
    mesh.scale = glm::vec3(1);
    mesh.position = camera.position + glm::vec3(0, 0, -4);
    CHECK(Culler::MeshInFrustum(camera, mesh));
    mesh.position.z = 2;
    CHECK(!Culler::MeshInFrustum(camera, mesh));
    Model model{};
    model.scale = mesh.scale;
    model.position = glm::vec3(20, 0, -10);
    CHECK(Culler::ModelInFrustum(camera, model));
    model.position.z = -11;
    CHECK(!Culler::ModelInFrustum(camera, model));
}

static void geometry()
{
    auto check = [](const auto& vertices, const auto& indices, size_t count) {
        CHECK(indices.size() == count);
        for (auto i : indices) CHECK(i < vertices.size());
    };
    check(Utils::triangleVertices, Utils::triangleIndices, 3);
    check(Utils::quadVertices, Utils::quadIndices, 6);
    check(Utils::pyramidVertices, Utils::pyramidIndices, 18);
    check(Utils::cubeVertices, Utils::cubeIndices, 36);
    CHECK(Utils::Get3DObjectLongestSide(2, 7, 4) == 7);
    CHECK(Utils::GetRandomFloat(4, 4) == 4);
    for (int i = 0; i < 128; ++i)
    {
        const float v = Utils::GetRandomFloat(3, -2);
        CHECK(v >= -2 && v <= 3);
    }
}

static void emit(ParticleSystem& p, float x, float lifetime)
{
    p.CreateParticle(ImVec4(x, 0, 0, 0), ImVec4(1,1,1,1), ImVec4(), ImVec4(), 1, 0, lifetime);
}

static void particles()
{
    ParticleSystem p;
    p.Init(0);
    emit(p, 0, 1);
    CHECK(RegressionAccess::pool(p).empty());
    p.Init(1000);
    emit(p, 1, 0);
    CHECK(!RegressionAccess::pool(p).back().active);
    for (int i = 0; i < 3000; ++i) emit(p, static_cast<float>(i), 1);
    for (int i = 0; i < 1000; ++i)
        CHECK(RegressionAccess::pool(p)[999 - i].position.x == 2000 + i);
    p.UpdateParticleData(0.25);
    CHECK(RegressionAccess::pool(p)[0].lifeRemaining == 0.75f);
    p.UpdateParticleData(0.75);
    for (const auto& particle : RegressionAccess::pool(p)) CHECK(!particle.active);
    p.End();
    p.End();
}

static void files()
{
    writeFile("empty", "");
    CHECK(Utils::GetFileContents("empty").empty());
    writeFile("binary", std::string("a\0b", 3));
    CHECK(Utils::GetFileContents("binary") == std::string("a\0b", 3));
    writeFile("lines", "first\nsecond");
    CHECK(Utils::GetFileLines("lines") == std::vector<std::string>({"first", "second"}));
    for (bool lines : {false, true})
    {
        try {
            if (lines) Utils::GetFileLines("absent.txt");
            else Utils::GetFileContents("absent.txt");
        } catch (const std::runtime_error& error) {
            CHECK(std::string(error.what()).find("absent.txt") != std::string::npos);
            continue;
        }
        throw std::runtime_error("Missing file was accepted");
    }
}

static void xml()
{
    XmlParser parser;
    CHECK(parser.Init(asset("src/xml/scene.xml").c_str(), 0));
    CHECK(parser.nodes.size() == 4 && parser.nodes[0].light && parser.nodes[0].renderer);
    CHECK(parser.nodes[1].renderer->tint == glm::vec3(1, 0, 1));
    CHECK(!parser.Init("absent.xml", 0));
    for (const char* data : {"<scene>", "<wrong/>", "", "<scene/>",
         "<scene version='1'/>", "<scene version='2'><object/></scene>",
         "<scene version='2'><light/></scene>", "<scene version='2'><gameObject/></scene>",
         "<scene version='2'><gameObject id='a'/><gameObject id='a'/></scene>",
         "<scene version='2'><gameObject id='a'><components><light/><light/></components></gameObject></scene>",
         "<scene version='2'><gameObject id='a'><components><script path='../x.lua'/></components></gameObject></scene>",
         "<scene version='2'><gameObject id='a'><transform><scale x='1x' y='1' z='1'/></transform></gameObject></scene>"})
    {
        writeFile("bad.xml", data);
        CHECK(!parser.Init("bad.xml", 0));
        CHECK(parser.nodes.size() == 4 && parser.nodes[0].id == "key-light");
    }
    writeFile("ok.xml", "<scene version='2'/>");
    CHECK(parser.Init("ok.xml", 0) && parser.nodes.empty());

    writeFile("nested.xml", R"(<scene version="2">
      <gameObject id="rig" name="Example">
        <transform><position x="5" y="0" z="0"/></transform>
        <components><script path="target.lua"/></components>
        <children>
          <gameObject id="first"><components><light/></components></gameObject>
          <gameObject id="second" name="Example">
            <components><light/><script path="target.lua"/></components>
          </gameObject>
        </children>
      </gameObject>
    </scene>)");
    CHECK(parser.Init("nested.xml", 0));
    CHECK(parser.nodes.size() == 3 && parser.nodes[2].parent == 0);
    CHECK(parser.nodes[0].children == std::vector<size_t>({1, 2}));
    std::vector<Model> lights, objects;
    parser.CreateModels(lights, objects);
    CHECK(objects.empty() && lights.size() == 2 && parser.groups.size() == 1);
    CHECK(lights[0].position.x == 5 && RegressionAccess::meshes(lights[1]).empty());
    writeFile("scripts.txt", "");
    writeFile("target.lua", R"(function Init()
        assert((self.kind == "group" and self.id == "rig") or
               (self.kind == "light" and self.id == "second"))
        engine.set(self.kind, self.index, "visible", false)
    end
    function Update(dt) end)");
    ScriptingSystem scripts;
    ScriptingSystem::Frame frame;
    frame.groups.resize(1);
    frame.lights.resize(2);
    if (!scripts.Reload("scripts.txt", frame, parser.attachments)) throw std::runtime_error(scripts.Error());
    CHECK(!frame.groups[0].visible && frame.lights[0].visible && !frame.lights[1].visible);
    CHECK(scripts.End(frame));
}

#include "lua_cases.inc"

static void image()
{
    int w, h, channels;
    auto* data = stbi_load(asset("resources/textures/default.png").c_str(), &w, &h, &channels, 4);
    CHECK(data != nullptr);
    stbi_image_free(data);
    CHECK(w > 0 && h > 0);
    CHECK(!stbi_load("missing.png", &w, &h, &channels, 4));
}

static void world()
{
    // CTest gives this case an isolated directory without a scene or GL context.
    World instance;
    CHECK(!instance.Init(fs::absolute("isolated/Assets")));
}

static void buffers()
{
    VAO vao;
    vao.Create();
    VBO vbo;
    EBO ebo;
    vbo.Create(std::vector<GLfloat>{});
    ebo.Create({});
    vao.LinkVBO(vbo, 2, 2 * sizeof(float), nullptr, 2);
    GLint size = 0;
    glGetVertexAttribiv(2, GL_VERTEX_ATTRIB_ARRAY_SIZE, &size);
    CHECK(size == 2);
    CHECK(glIsVertexArray(vao.id));
    vao.Delete();
    CHECK(!glIsVertexArray(vao.id));
    CHECK(glIsBuffer(vbo.id) && glIsBuffer(ebo.id));
    ebo.Delete();
    vbo.Delete();
    Culler::BackFaceCulling();
    GLint mode;
    glGetIntegerv(GL_CULL_FACE_MODE, &mode);
    CHECK(glIsEnabled(GL_CULL_FACE) && mode == GL_BACK);
    Culler::FrontFaceCulling();
    glGetIntegerv(GL_CULL_FACE_MODE, &mode);
    CHECK(mode == GL_FRONT);
}

static void objectShader(Shader& s)
{
    CHECK(s.Create(asset("src/shaders/object.vert").c_str(), asset("src/shaders/object.frag").c_str()));
}

static void shaders()
{
    Shader s;
    auto vert = asset("src/shaders/object.vert");
    auto frag = asset("src/shaders/object.frag");
    auto failure = [&](const std::string& vertex, const std::string& fragment) {
        std::ostringstream errors;
        struct RestoreStream
        {
            std::streambuf* previous;
            ~RestoreStream() { std::cerr.rdbuf(previous); }
        } restore{std::cerr.rdbuf(errors.rdbuf())};
        CHECK(!s.Create(vertex.c_str(), fragment.c_str()));
        CHECK(glGetError() == GL_NO_ERROR);
        const auto message = errors.str();
        CHECK(message.find("[ERROR] [Shader] ") == 0);
        CHECK(message.back() == '\n' && message.find('\0') == std::string::npos);
        return message;
    };
    auto missing = failure("absent", frag);
    CHECK(missing.find("Vertex source load failed") != std::string::npos);
    CHECK(missing.find("absent") != std::string::npos);
    CHECK(failure(vert, "absent").find("Fragment source load failed") != std::string::npos);
    CHECK(s.id == 0);
    objectShader(s);
    const auto old = s.id;
    writeFile("bad", "#version 330 core\ninvalid syntax");
    // Some drivers link mismatched varyings. Conflict with the active mat4 model in object.vert instead.
    writeFile("mismatch", "#version 330 core\nuniform vec4 model; out vec4 result; void main(){result=model;}");
    CHECK(failure("bad", frag).find("Vertex compilation failed\n  File: bad\n") != std::string::npos);
    CHECK(failure(vert, "bad").find("Fragment compilation failed\n  File: bad\n") != std::string::npos);
    auto link = failure(vert, "mismatch");
    CHECK(link.find("Program linking failed\n  Vertex: " + vert + "\n  Fragment: mismatch\n") != std::string::npos);

    // Compare with the driver's own output. Drivers may limit #error text themselves.
    const std::string source = "#version 330 core\n#error " + std::string(2048, 'x') + " END_OF_LOG\n";
    writeFile("long.vert", source);
    const auto probe = glCreateShader(GL_VERTEX_SHADER);
    const char* code = source.c_str();
    glShaderSource(probe, 1, &code, nullptr);
    glCompileShader(probe);
    GLint length = 0;
    glGetShaderiv(probe, GL_INFO_LOG_LENGTH, &length);
    std::string expected(static_cast<size_t>(length), '\0');
    GLsizei written = 0;
    glGetShaderInfoLog(probe, length, &written, expected.data());
    glDeleteShader(probe);
    expected.resize(static_cast<size_t>(written));
    const auto diagnostic = failure("long.vert", frag);
    if (expected.empty())
        CHECK(diagnostic.find("No diagnostic provided") != std::string::npos);
    else
        CHECK(diagnostic.find(expected) != std::string::npos);
    CHECK(s.id == old && glIsProgram(old));
    CHECK(s.Create(asset("src/shaders/light.vert").c_str(), asset("src/shaders/light.frag").c_str()));
    CHECK(!glIsProgram(old));
    s.Delete();
    s.Delete();
    CHECK(!s.id);
}

static void lighting()
{
    Shader s;
    objectShader(s);
    s.Use();
    s.InitMatrices(glm::mat4(1), glm::mat4(1));
    Mesh mesh{}, parent{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    auto vertices = Utils::quadVertices;
    for (auto& vertex : vertices)
    {
        vertex.coords.z = 0;
        vertex.normals = glm::vec3(0, 0, 2);
    }
    mesh.CreateBuffers(vertices, Utils::quadIndices, parent, glm::vec3(0),
                       glm::vec3(0), glm::vec3(1), glm::vec3(1));
    glViewport(0, 0, 33, 33);
    glDisable(GL_DITHER);
    auto pixel = [&](glm::vec3 light, glm::vec3 eye, float ambient, float diffuse, float specular) {
        s.InitMaterial(light, glm::vec3(1), eye, glm::vec3(ambient), glm::vec3(diffuse),
                       glm::vec3(specular), 32);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        mesh.Draw(s.id);
        unsigned char rgba[4]{};
        glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        return static_cast<int>(rgba[0]);
    };
    const glm::vec3 eye(0, 0, 1);
    CHECK(pixel(eye, eye, 0, 0, 1) >= 252);
    CHECK(pixel({1,0,-0.1f}, {-1,0,0.1f}, 0, 0, 1) <= 2);
    CHECK(std::abs(pixel({1,0,-0.1f}, {-1,0,0.1f}, 0.2f, 0, 1) - 51) <= 2);
    CHECK(std::abs(pixel(eye, eye, 0, 0.5f, 0) - 128) <= 2);
    // Independent diffuse and specular maps, then a tangent-space normal.
    writeFile("dark.ppm", "P6\n1 1\n255\n   ");
    writeFile("shine.ppm", "P6\n1 1\n255\n@@@");
    writeFile("side.ppm", std::string("P6\n1 1\n255\n") + std::string("\xff\x80\x80", 3));
    mesh.textures = {{"texture_specular","shine.ppm"}, {"texture_diffuse","dark.ppm"}};
    glActiveTexture(GL_TEXTURE3);
    CHECK(mesh.CreateTextures(s.id, 0, GL_TEXTURE_2D, GL_NEAREST, GL_REPEAT));
    CHECK(std::abs(pixel(eye,eye,1,0,0) - 32) <= 2);
    CHECK(std::abs(pixel(eye,eye,0,0,1) - 64) <= 2);
    GLint active;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    CHECK(active == GL_TEXTURE3);
    mesh.textures = {{"texture_normal","side.ppm"}};
    CHECK(mesh.CreateTextures(s.id, 0, GL_TEXTURE_2D, GL_NEAREST, GL_REPEAT));
    CHECK(pixel(eye,eye,0,1,0) < 6);
    writeFile("slope.pgm", std::string("P5\n3 1\n255\n") + std::string("\x00\x80\xff",3));
    mesh.textures = {{"texture_height","slope.pgm"}};
    CHECK(mesh.CreateTextures(s.id, 0, GL_TEXTURE_2D, GL_NEAREST, GL_REPEAT));
    CHECK(std::abs(pixel(eye,eye,0,1,0) - 180) <= 3);
    mesh.DeleteTextures();
    CHECK(pixel(eye,eye,0,1,0) >= 252);
    mesh.rotation.y = 60;
    CHECK(std::abs(pixel(eye, eye, 0, 1, 0) - 128) <= 2);
    mesh.DeleteBuffers();
    s.Delete();
}

static void model()
{
    writeFile("triangle.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0.25 0.75\nvt 1 0\nvt 0 1\nf 1/1 2/2 3/3\n");
    Model parent{}, model{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    model.Import(parent, "triangle.obj", glm::vec3(0), glm::vec3(0), glm::vec3(1), glm::vec3(1));
    const auto& meshes = RegressionAccess::meshes(model);
    CHECK(meshes.size() == 1);
    CHECK(meshes[0].indices.size() == 3 && meshes[0].vertices.size() == 3);
    const auto& vertex = meshes[0].vertices[0];
    CHECK(vertex.normals.z > 0.99f);
    CHECK(vertex.textCoords == glm::vec2(0.25f, 0.75f));
    model.DeleteBuffers();
}

static void texture()
{
    // Use an explicit destination while the handle ownership issue (#28) is open.
    writeFile("image.ppm", "P6\n4 1\n255\nabcdefghijkl");
    Texture texture;
    GLuint target;
    glGenTextures(1, &target);
    texture.Create("image.ppm", 0, GL_TEXTURE0);
    texture.Bind(GL_TEXTURE_2D, target);
    CHECK(texture.GenerateMipmap(GL_LINEAR, GL_REPEAT) == 0);
    GLint width = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 1, GL_TEXTURE_WIDTH, &width);
    CHECK(width == 2);
    texture.Unbind();
    texture.Delete(target);
    CHECK(!glIsTexture(target));
}

static void particleGpu()
{
    Shader s;
    objectShader(s);
    s.Use();
    s.InitMatrices(glm::mat4(1), glm::mat4(1));
    Mesh parent{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    ParticleSystem p;
    p.Init(1);
    p.DrawParticle(s.id, parent);
    CHECK(!RegressionAccess::ready(p));
    emit(p, 0, 1);
    p.DrawParticle(s.id, parent);
    auto id = RegressionAccess::quad(p);
    CHECK(glIsVertexArray(id));
    for (int i = 0; i < 10; ++i) p.DrawParticle(s.id, parent);
    CHECK(RegressionAccess::quad(p) == id);
    p.End();
    p.End();
    CHECK(!glIsVertexArray(id));
    s.Delete();
}

void RegressionAccess::photoMode()
{
    GuiDrawer::Init();
    GuiDrawer::Draw();
    InputManager in;
    in.Bind("toggleHud", GLFW_KEY_F10);
    in.Bind("exitPhoto", GLFW_KEY_ESCAPE);
    auto ui = [&](float x, bool down, bool f10 = false, bool escape = false) {
        auto& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(800, 600);
        io.MousePos = ImVec2(x, 18);
        io.MouseDown[0] = down;
        in.Button(GLFW_KEY_F10, f10);
        in.Button(GLFW_KEY_ESCAPE, escape);
        io.DeltaTime = 1.f / 60;
        ImGui::NewFrame();
        hud(nullptr, in.Consume());
        ImGui::Render();
    };
    auto click = [&](float x) {
        ui(x, false);
        ui(x, true);
        ui(x, false);
    };

    World w;
    w.camera.Init(800, 600, {0,0,0}, 70, 0.1f, 20);
    w.meshObjects.resize(2);
    for (auto& m : w.meshObjects)
    {
        m.position = m.rotation = glm::vec3(0);
        m.color = m.scale = glm::vec3(1);
    }
    w.particleSystem.Init(1);
    emit(w.particleSystem, 0, 1);
    writeFile("clock.lua", "function Update(dt) engine.setCamera(engine.time(),dt,0) end");
    w.CaptureFrame();
    CHECK(w.scripts.Load("clock.lua", w.frame));
    Engine::deltaTime = 0.125;
    w.ViewCamera();
    w.Simulate();
    CHECK(w.camera.position.x == 0.125f);
    const auto particle = pool(w.particleSystem).front();
    ui(0, false);
    click(450);
    CHECK(GuiDrawer::PhotoMode());
    const auto* panel = ImGui::FindWindowByName("##PhotoMode");
    CHECK(panel && panel->Active && (panel->Flags & ImGuiWindowFlags_NoMove));
    CHECK(!ImGui::FindWindowByName("##Emitter")->Active);
    w.ResolveCollisions();
    CHECK(w.meshObjects[0].position == glm::vec3(0));
    auto& photo = w.ViewCamera();
    CHECK(&photo != &w.camera && photo.position == w.camera.position);
    photo.position.x = 99;
    Engine::deltaTime = 2;
    for (int i = 0; i < 5; ++i)
    {
        CHECK(w.ViewCamera().position.x == 99);
        w.Simulate();
        w.ResolveCollisions();
    }
    CHECK(w.gameTime == 0.125 && w.camera.position.x == 0.125f);
    CHECK(w.meshObjects[0].position == glm::vec3(0));
    CHECK(pool(w.particleSystem).front().lifeRemaining == particle.lifeRemaining);
    CHECK(pool(w.particleSystem).front().position == particle.position);
    click(160);
    ui(0, false);
    CHECK(!panel->Active && !ImGui::FindWindowByName("##PinguBar")->Active);
    ui(0, false, true);
    CHECK(panel->Active && ImGui::FindWindowByName("##PinguBar")->Active);
    ui(0, false);
    ui(0, false, true);
    CHECK(!panel->Active && !ImGui::FindWindowByName("##PinguBar")->Active);
    ui(0, false, false, true);
    CHECK(!GuiDrawer::PhotoMode() && !panel->Active);
    CHECK(ImGui::FindWindowByName("##PinguBar")->Active);
    CHECK(ImGui::FindWindowByName("##Emitter")->Active);
    CHECK(w.ViewCamera().position.x == 0.125f);
    click(450);
    CHECK(GuiDrawer::PhotoMode() && panel->Active);
    click(60);
    CHECK(!GuiDrawer::PhotoMode() && w.ViewCamera().position.x == 0.125f);
    Engine::deltaTime = 0.125;
    w.Simulate();
    w.ResolveCollisions();
    CHECK(w.camera.position.x == 0.25f && w.gameTime == 0.25);
    CHECK(pool(w.particleSystem).front().lifeRemaining == 0.75f);
    CHECK(w.meshObjects[0].position.x == 1);
    CHECK(w.scripts.End(w.frame));
    w.particleSystem.End();
    GuiDrawer::End();
}

static void luaHud()
{
    GuiDrawer::Init();
    GuiDrawer::Draw();
    ScriptingSystem scripts;
    ScriptingSystem::Frame state;
    state.meshes.resize(1);
    writeFile("scripts.txt", "move.lua mesh 1");
    writeFile("move.lua", "local n=0 function Update() n=n+1 engine.setCamera(n,0,0) end");
    using Cmd = ScriptingSystem::Command;
    auto frame = [&](float x, float y, bool down) {
        auto& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(800, 600);
        io.MousePos = ImVec2(x, y);
        io.MouseDown[0] = down;
        io.DeltaTime = 1.f / 60;
        ImGui::NewFrame();
        const auto cmd = RegressionAccess::hud(&scripts);
        ImGui::Render();
        return cmd;
    };
    auto click = [&](float x, float y, Cmd expected, bool ok = true) {
        CHECK(frame(x,y,false) == Cmd::Idle);
        CHECK(frame(x,y,true) == Cmd::Idle);
        const auto cmd = frame(x,y,false);
        CHECK(cmd == expected);
        CHECK(scripts.Control(cmd, "scripts.txt", state) == ok);
    };
    frame(0,0,false);
    click(340, 18, Cmd::Idle);
    const auto* panel = ImGui::FindWindowByName("##Lua");
    CHECK(panel && panel->Active && (panel->Flags & ImGuiWindowFlags_NoMove));
    click(80, 98, Cmd::Reload);
    CHECK(scripts.Count() == 1 && scripts.InstanceName(0) == "move.lua  /  mesh 1");
    CHECK(scripts.Update(state) && state.camera.x == 1);
    click(80, 131, Cmd::Pause);
    CHECK(scripts.Paused() && scripts.Update(state) && state.camera.x == 1);
    click(80, 164, Cmd::Step);
    CHECK(scripts.Update(state) && state.camera.x == 2);
    CHECK(scripts.Update(state) && state.camera.x == 2);
    writeFile("move.lua", "function Update(");
    click(80, 98, Cmd::Reload, false);
    CHECK(scripts.Paused() && !scripts.LastError().empty());
    click(80, 131, Cmd::Resume);
    CHECK(scripts.Update(state) && state.camera.x == 3 && !scripts.LastError().empty());
    writeFile("move.lua", "function Update() engine.setCamera(42,0,0) end");
    click(80, 98, Cmd::Reload);
    CHECK(scripts.LastError().empty() && scripts.Update(state) && state.camera.x == 42);
    click(240, 131, Cmd::Stop);
    CHECK(!scripts.Count() && !scripts.Paused());
    click(80, 131, Cmd::Idle);
    GuiDrawer::End();
}

static void fixedHud()
{
    GuiDrawer::Init();
    GuiDrawer::Draw(); // Initialize the font atlas and platform backend.
    auto frame = [](float x, float y, bool down, float width = 800, float height = 600) {
        auto& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(width, height);
        io.MousePos = ImVec2(x, y);
        io.MouseDown[0] = down;
        io.DeltaTime = 1.f / 60;
        ImGui::NewFrame();
        RegressionAccess::hud();
        ImGui::Render();
        CHECK(ImGui::GetDrawData()->Valid);
    };
    auto click = [&](float x, float y) {
        frame(x, y, false);
        frame(x, y, true);
        frame(x, y, false);
    };
    auto panel = [](const char* name) {
        auto* w = ImGui::FindWindowByName(name);
        CHECK(w && w->Active);
        CHECK((w->Flags & ImGuiWindowFlags_NoMove) && (w->Flags & ImGuiWindowFlags_NoResize));
        return w;
    };
    frame(0, 0, false);
    CHECK(panel("##PinguBar")->Pos.y == 0);
    CHECK(panel("##Emitter")->Pos.y > 38);
    GuiDrawer::particleLifeTime = 2.5f;
    click(230, 18);
    CHECK(panel("##Settings")->Pos.y > 38);
    CHECK(!ImGui::FindWindowByName("##Emitter")->Active);
    CHECK(glIsEnabled(GL_DEPTH_TEST) && glIsEnabled(GL_CULL_FACE));
    // Exercise the fixed 800x600 layout with real ImGui mouse transitions.
    click(32, 103); // VSync
    int x, y, w, h;
    glfwGetWindowPos(window, &x, &y);
    glfwGetWindowSize(window, &w, &h);
    click(142, 103); // Fullscreen
    CHECK(glfwGetWindowMonitor(window) == glfwGetPrimaryMonitor());
    CHECK(glfwGetCurrentContext() == window && glGetString(GL_VERSION));
    click(142, 103);
    CHECK(!glfwGetWindowMonitor(window));
    int restoredX, restoredY, restoredW, restoredH;
    glfwGetWindowPos(window, &restoredX, &restoredY);
    glfwGetWindowSize(window, &restoredW, &restoredH);
    CHECK(restoredW == w && restoredH == h);
    CHECK(restoredX == x && restoredY == y);
    click(32, 167); // Wireframe
    GLint mode[2]{};
    glGetIntegerv(GL_POLYGON_MODE, mode);
    CHECK(mode[0] == GL_LINE);
    click(32, 197);
    CHECK(!glIsEnabled(GL_DEPTH_TEST));
    click(32, 227);
    CHECK(!glIsEnabled(GL_CULL_FACE));
    click(142, 103);
    CHECK(glfwGetWindowMonitor(window));
    click(90, 318);
    CHECK(!glfwGetWindowMonitor(window));
    glGetIntegerv(GL_POLYGON_MODE, mode);
    CHECK(mode[0] == GL_FILL && glIsEnabled(GL_DEPTH_TEST) && glIsEnabled(GL_CULL_FACE));
    click(230, 18);
    CHECK(!ImGui::FindWindowByName("##Settings")->Active);
    click(105, 18);
    frame(0, 0, false, 300, 240);
    const auto* emitter = panel("##Emitter");
    CHECK(emitter->Pos.x + emitter->Size.x <= 300 && emitter->Pos.y + emitter->Size.y <= 240);
    CHECK(GuiDrawer::particleLifeTime == 2.5f);
    GuiDrawer::End();
}

static void gui()
{
    GuiDrawer::Init();
    CHECK(ImGui::GetCurrentContext());
    GuiDrawer::Draw();
    CHECK(ImGui::GetDrawData() && ImGui::GetDrawData()->Valid);
    GuiDrawer::End();
    CHECK(!ImGui::GetCurrentContext());
}

#include "scene_cases.inc"
#include "hierarchy_cases.inc"
#include "project_cases.inc"
#include "scene_store.inc"
#include "placement_cases.inc"
#include "runtime_cases.inc"
#include "culling_cases.inc"
#include "input_cases.inc"

int main(int argc, char** argv)
{
    if (argc != 3) return 2;
    root = argv[2];
    struct Case { const char* name; void (*run)(); bool gl; };
    const Case cases[] = {
        {"frustum_planes", frustumPlanes, false},
        {"camera_turn", cameraTurn, false},
        {"unequal_radii", unequalRadii, false},
        {"particle_motion", particleMotion, false},
        {"lua_recovery", luaRecovery, false}, {"lua_bindings", luaBindings, false},
        {"lua_gameplay", luaGameplay, false}, {"lua_reload", luaReload, false},
        {"lua_validation", luaValidation, false},
        {"context_restart", contextRestart, true},
        {"input_edges", inputEdges, false}, {"input_routing", inputRouting, false},
        {"input_replay", inputReplay, false}, {"input_callbacks", inputCallbacks, true},
        {"idle_input", idleInput, true},
        {"frame_clock", frameClock, true},
        {"import_recovery", importRecovery, true},
        {"texture_rows", textureRows, true},
        {"light_pixels", lightPixels, true},
        {"particle_interpolation", particleInterpolation, true},
        {"bounds_planes", boundsPlanes, false}, {"bounds_camera", boundsCamera, false},
        {"culled_draw", culledDraw, true},
        {"collisions", collisions, false}, {"camera", camera, false}, {"geometry", geometry, false},
        {"particles", particles, false}, {"files", files, false}, {"xml", xml, false},
        {"lua", script, false}, {"image", image, false}, {"world", world, false},
        {"buffers", buffers, true}, {"shaders", shaders, true}, {"lighting", lighting, true},
        {"model", model, true}, {"texture", texture, true}, {"particle_gpu", particleGpu, true},
        {"photo_mode", RegressionAccess::photoMode, true}, {"lua_hud", luaHud, true}, {"fixed_hud", fixedHud, true}, {"gui", gui, true}, {"scene_assets", sceneAssets, false},
        {"scene_store", sceneStore, false},
        {"project_files", projectFiles, false}, {"project_hud", RegressionAccess::projectHud, true},
        {"placement", RegressionAccess::placement, true}, {"project_rendering", projectRendering, true},
        {"scene_edits", sceneEdits, false}, {"hierarchy_hud", RegressionAccess::hierarchyHud, true},
        {"hierarchy_pixels", hierarchyPixels, true}, {"hierarchy", hierarchy, true}, {"siblings", siblingIsolation, true},
        {"parent_transform", parentTransform, true}, {"transforms", transforms, true},
        {"collision_render", collisionRender, true}, {"materials", materials, true},
        {"ambient_scene", ambientScene, true}, {"demo_scene", demoScene, true}, {"mesh_materials", meshMaterials, true}
    };
    for (const auto& test : cases)
    {
        if (std::string(argv[1]) != test.name) continue;
        try {
            if (test.gl)
            {
                CHECK(Engine::Init() == 0);
                glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
                window = Engine::CreateWindow(64, 64, false);
                CHECK(window);
                CHECK(glGetString(GL_VERSION));
            }
            test.run();
            if (window)
            {
                CHECK(glGetError() == GL_NO_ERROR);
                Engine::End(window);
            }
            return 0;
        } catch (const std::exception& e) {
            std::cerr << test.name << " failed: " << e.what() << '\n';
            if (window) Engine::End(window);
            return 1;
        }
    }
    return 2;
}
