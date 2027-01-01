static void frustumPlanes()
{
    Engine::aspectRatio = 2;
    Camera c;
    c.Init(800, 400, glm::vec3(3, 2, 1), 90, 1, 10);
    Mesh mesh{};
    Model model{};
    mesh.scale = model.scale = glm::vec3(0.25f, 1, 0.5f);
    auto visible = [&](glm::vec3 offset, bool expected) {
        mesh.position = model.position = c.position + offset;
        CHECK(Culler::MeshInFrustum(c, mesh) == expected);
        CHECK(Culler::ModelInFrustum(c, model) == expected);
    };
    for (float sign : {-1.f, 1.f})
    {
        visible({sign * 8.5f, 0, -4}, true);
        visible({sign * 9.5f, 0, -4}, false);
        visible({0, sign * 4.5f, -4}, true);
        visible({0, sign * 5.f, -4}, false);
    }
    visible({0, 0, -0.5f}, true);
    visible({0, 0, -0.25f}, false);
    visible({0, 0, -10.5f}, true);
    visible({0, 0, -10.75f}, false);
}

static void cameraTurn()
{
    Camera c;
    c.Init(640, 640, glm::vec3(-3, 1, 2), 90, 1, 10);
    c.forward = glm::vec3(1, 0, 0);
    Mesh m{};
    m.scale = glm::vec3(1);
    m.position = c.position + glm::vec3(4, 0, 6);
    glm::mat4 view, projection;
    Engine::aspectRatio = 1;
    c.UpdateMatrices(view, projection);
    CHECK(!Culler::MeshInFrustum(c, m));
    Engine::aspectRatio = 2;
    c.UpdateMatrices(view, projection);
    CHECK(Culler::MeshInFrustum(c, m));
    const auto clip = projection * view * glm::vec4(m.position, 1);
    CHECK(std::abs(clip.x / clip.w - 0.75f) < 1e-5f);
    for (float depth : {1.f, 10.f})
    {
        const auto p = projection * view * glm::vec4(c.position + depth * c.forward, 1);
        CHECK(std::abs(p.z / p.w - (depth == 1 ? -1.f : 1.f)) < 1e-5f);
    }
}

static void unequalRadii()
{
    std::vector<Mesh> meshes(1);
    std::vector<Model> models(1);
    meshes[0].scale = glm::vec3(1, 4, 1);
    models[0].scale = glm::vec3(1, 1, 2);
    models[0].position = glm::vec3(8, 3, 1);
    meshes[0].position = glm::vec3(7, 3, 1);
    for (int i = 0; i < 3; ++i)
    {
        CollisionManager::Uncollide(meshes, models);
        CHECK(meshes[0].position == glm::vec3(5, 3, 1));
        CHECK(models[0].position == glm::vec3(8, 3, 1));
    }
}

static void particleMotion()
{
    ParticleSystem p;
    p.Init(2);
    p.CreateParticle(ImVec4(1,2,3,0), ImVec4(), ImVec4(), ImVec4(2,-3,4,0), 2, 1, 2);
    const auto start = RegressionAccess::pool(p).back();
    CHECK(start.active && start.position == glm::vec3(1,2,3));
    CHECK(glm::length(start.speed - glm::vec3(2,-3,4)) <= 0.87f);
    p.UpdateParticleData(0);
    CHECK(RegressionAccess::pool(p).back().position == start.position);
    p.UpdateParticleData(0.25);
    p.UpdateParticleData(0.5);
    const auto& current = RegressionAccess::pool(p).back();
    CHECK(glm::length(current.position - start.position - start.speed * 0.75f) < 1e-5f);
    CHECK(current.lifeRemaining == 1.25f);
    p.UpdateParticleData(3);
    CHECK(!current.active);
    const auto stopped = current.position;
    p.UpdateParticleData(1);
    CHECK(current.position == stopped);
    p.Init(1);
    emit(p, 9, -1);
    CHECK(!RegressionAccess::pool(p).front().active);
    emit(p, 7, 1);
    CHECK(RegressionAccess::pool(p).front().position.x == 7);
    p.End();
}

static void contextRestart()
{
    CHECK(glfwGetCurrentContext() == window);
    CHECK(glGetError() == GL_NO_ERROR);
    Engine::End(window);
    window = nullptr;
    CHECK(Engine::Init() == 0);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    window = Engine::CreateWindow(96, 64, false);
    CHECK(window && glfwGetCurrentContext() == window);
    CHECK(Engine::resX == 96 && Engine::resY == 64 && Engine::aspectRatio == 1.5f);
    Shader s;
    objectShader(s);
    s.Delete();
    gui();
}

static void idleInput()
{
    Camera c;
    c.Init(64, 64, glm::vec3(3, 2, 1), 60, 0.1f, 20);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    c.TreatInputs(WindowSystem::Poll(false, false, false), 0.5);
    CHECK(glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_NORMAL);
    CHECK(c.position == glm::vec3(3, 2, 1));
    CHECK(c.forward == glm::vec3(0, 0, -1));
    CHECK(c.right == glm::vec3(1, 0, 0));
}

static void frameClock()
{
    Engine::previousTime = 0;
    for (double t : {1.0, 2.5, 6.0})
    {
        const double previous = Engine::previousTime;
        glfwSetTime(t);
        Engine::SetTimeValues();
        CHECK(Engine::elapsedTime >= t && Engine::elapsedTime <= glfwGetTime());
        CHECK(Engine::previousTime == Engine::elapsedTime);
        CHECK(Engine::deltaTime == Engine::elapsedTime - previous);
    }
}

static void importRecovery()
{
    Model parent{}, m{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    auto read = [&](const char* path) {
        m.Import(parent, path, glm::vec3(0), glm::vec3(0), glm::vec3(1), glm::vec3(1));
    };
    writeFile("empty.obj", "");
    read("missing.obj");
    CHECK(RegressionAccess::meshes(m).empty());
    read("empty.obj");
    CHECK(RegressionAccess::meshes(m).empty());
    writeFile("quad.obj", "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n");
    read("quad.obj");
    const auto& parts = RegressionAccess::meshes(m);
    CHECK(parts.size() == 1 && parts.front().indices.size() == 6);
    for (auto i : parts.front().indices) CHECK(i < parts.front().vertices.size());
    m.DeleteBuffers();
}

static void sampleGrayAlpha()
{
    // Read an interior texel and the border through the sampler, including alpha.
    writeFile("sample.vert", R"(#version 330 core
        void main() {
            vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
            gl_Position = vec4(p, 0.0, 1.0);
        })");
    writeFile("sample.frag", R"(#version 330 core
        uniform sampler2D image;
        out vec4 color;
        void main() {
            color = texture(image, vec2(gl_FragCoord.x < 1.0 ? 0.1 : -1.0, 0.25));
        })");
    Shader shader;
    CHECK(shader.Create("sample.vert", "sample.frag"));
    shader.Use();
    glUniform1i(glGetUniformLocation(shader.id, "image"), 0);

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    GLuint fbo, buffer, vao;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(1, &buffer);
    glBindRenderbuffer(GL_RENDERBUFFER, buffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 2, 1);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, buffer);
    CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glViewport(0, 0, 2, 1);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    unsigned char pixels[8]{};
    glReadPixels(0, 0, 2, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glDeleteVertexArrays(1, &vao);
    glDeleteRenderbuffers(1, &buffer);
    glDeleteFramebuffers(1, &fbo);
    glUseProgram(0);
    shader.Delete();

    const int expected[] = {'a', 'a', 'a', 'G', 64, 128, 191, 223};
    for (int i = 0; i < 8; ++i) CHECK(std::abs(pixels[i] - expected[i]) <= 1);
}

static void checkTextureRows(int channels, GLenum format, bool border)
{
    // Uncompressed 3x2 TGA with a bottom-left origin. TGA stores color pixels as BGR(A).
    std::string image(18, '\0');
    image[2] = channels == 2 ? 3 : 2;
    image[12] = 3;
    image[14] = 2;
    image[16] = static_cast<char>(8 * channels);
    image[17] = channels == 3 ? 0 : 8;
    std::string expected;
    for (int i = 0; i < 6; ++i)
    {
        auto pixel = std::string("RGBA", channels);
        pixel[0] = static_cast<char>('a' + i);
        if (channels == 2 && border) expected += std::string(3, pixel[0]) + pixel[1];
        else expected += pixel;
        if (channels >= 3) std::swap(pixel[0], pixel[2]);
        image += pixel;
    }
    writeFile("rows.tga", image);

    GLuint id;
    glGenTextures(1, &id);
    Texture texture;
    CHECK(texture.Create("rows.tga", 0, GL_TEXTURE0));
    texture.Bind(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
    if (border)
    {
        float color[4] = {0.25f, 0.5f, 0.75f, 0.875f};
        CHECK(texture.GenerateMipmap(GL_NEAREST, color) == 0);
        if (channels == 2) sampleGrayAlpha();
        float actual[4];
        glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, actual);
        for (int i = 0; i < 4; ++i) CHECK(actual[i] == color[i]);
    }
    else CHECK(texture.GenerateMipmap(GL_NEAREST, GL_REPEAT) == 0);

    GLint alignment, width, height;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    CHECK(alignment == 8);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    CHECK(width == 3 && height == 2);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    std::string pixels(expected.size(), '\0');
    glGetTexImage(GL_TEXTURE_2D, 0, channels == 2 && border ? GL_RGBA : format, GL_UNSIGNED_BYTE, pixels.data());
    CHECK(pixels == expected);
    if (channels == 2 && !border)
    {
        GLint swizzle[4];
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
        CHECK(swizzle[0] == GL_RED && swizzle[1] == GL_RED && swizzle[2] == GL_RED && swizzle[3] == GL_GREEN);
    }
    texture.Unbind();
    texture.Delete(id);
}

static void textureRows()
{
    GLint pack, unpack;
    glGetIntegerv(GL_PACK_ALIGNMENT, &pack);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack);
    for (bool border : {false, true})
    {
        checkTextureRows(2, GL_RG, border);
        checkTextureRows(3, GL_RGB, border);
        checkTextureRows(4, GL_RGBA, border);
    }
    glPixelStorei(GL_PACK_ALIGNMENT, pack);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack);

    // Four bytes per row also work with the default GL pack/unpack alignment.
    writeFile("gray.pgm", "P5\n4 2\n255\nabcdefgh");
    GLuint id;
    glGenTextures(1, &id);
    Texture t;
    CHECK(t.Create("gray.pgm", 0, GL_TEXTURE1));
    CHECK(!t.Create("missing-image.png", 0, GL_TEXTURE1));
    CHECK(t.GenerateMipmap(GL_NEAREST, GL_REPEAT) == -1);
    CHECK(!t.Create(nullptr, 0, GL_TEXTURE1));
    writeFile("not-image.tga", "not an image");
    CHECK(!t.Create("not-image.tga", 0, GL_TEXTURE1));
    CHECK(t.Create("gray.pgm", 0, GL_TEXTURE1));
    t.Bind(GL_TEXTURE_2D, id);
    CHECK(t.GenerateMipmap(GL_NEAREST, GL_CLAMP_TO_BORDER) == -1);
    CHECK(t.GenerateMipmap(GL_NEAREST, GL_CLAMP_TO_EDGE) == 0);
    GLint value;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &value);
    CHECK(value == GL_TEXTURE1);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &value);
    CHECK(value == GL_CLAMP_TO_EDGE);
    unsigned char pixels[8]{};
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    CHECK(std::string(reinterpret_cast<char*>(pixels), 8) == "efghabcd");
    t.Unbind();

    Shader shader;
    objectShader(shader);
    shader.Use();
    Mesh mesh;
    mesh.textures = {{"texture_diffuse", "rows.tga"}};
    const glm::vec3 border(0.25f, 0.5f, 0.75f);
    glEnable(GL_TEXTURE_2D); // Invalid capability in a core profile, unrelated to loading.
    CHECK(mesh.CreateTextures(shader.id, id, GL_TEXTURE_2D, GL_NEAREST, border));
    CHECK(RegressionAccess::textured(mesh));
    t.Bind(GL_TEXTURE_2D, RegressionAccess::mapID(mesh, 0));
    float actual[4];
    glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, actual);
    CHECK(actual[0] == border.r && actual[1] == border.g && actual[2] == border.b && actual[3] == 1.0f);
    t.Unbind();

    // A name already bound to another target must not redirect an upload.
    GLuint cube;
    glGenTextures(1, &cube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cube);
    Texture rejected;
    CHECK(rejected.Create("gray.pgm", 0, GL_TEXTURE0));
    rejected.Bind(GL_TEXTURE_2D, RegressionAccess::mapID(mesh,0));
    rejected.Bind(GL_TEXTURE_2D, cube);
    CHECK(rejected.GenerateMipmap(GL_NEAREST, GL_REPEAT) == -1);
    GLint preserved = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &preserved);
    CHECK(preserved == 3);
    rejected.Unbind();
    glDeleteTextures(1, &cube);

    // An undersized unpack buffer rejects the transfer even though the old level
    // already has the requested size. A width/height query alone would pass.
    GLuint pbo;
    glGenBuffers(1, &pbo);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, pbo);
    glBufferData(GL_PIXEL_UNPACK_BUFFER, 1, nullptr, GL_STATIC_DRAW);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 8);
    CHECK(glGetError() == GL_NO_ERROR);
    CHECK(!mesh.CreateTextures(shader.id, id, GL_TEXTURE_2D, GL_NEAREST, border));
    CHECK(!RegressionAccess::textured(mesh));
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &value);
    CHECK(value == 8);
    CHECK(glGetError() == GL_NO_ERROR);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glDeleteBuffers(1, &pbo);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack);
    CHECK(mesh.CreateTextures(shader.id, id, GL_TEXTURE_2D, GL_NEAREST, GL_REPEAT));
    mesh.textures[0].path = "missing-image.png";
    CHECK(!mesh.CreateTextures(shader.id, id, GL_TEXTURE_2D, GL_NEAREST, GL_REPEAT));
    CHECK(!RegressionAccess::textured(mesh));
    CHECK(!mesh.CreateTextures(shader.id, id, GL_TEXTURE_2D, GL_NEAREST, border));
    shader.Delete();
    t.Delete(id);
}

static void lightPixels()
{
    Shader s;
    CHECK(s.Create(asset("src/shaders/light.vert").c_str(), asset("src/shaders/light.frag").c_str()));
    s.Use();
    s.InitMatrices(glm::mat4(1), glm::mat4(1));
    Mesh parent{}, m{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    m.CreateBuffers(Utils::quadVertices, Utils::quadIndices, parent, glm::vec3(0),
                    glm::vec3(0), glm::vec3(1), glm::vec3(1, 0.5f, 0.25f));
    glViewport(0, 0, 32, 32);
    glDisable(GL_DITHER);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m.Draw(s.id);
    unsigned char pixel[4]{};
    glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    CHECK(pixel[0] == 255 && std::abs(pixel[1] - 128) <= 1 && std::abs(pixel[2] - 64) <= 1);
    m.position.x = 3;
    glClear(GL_COLOR_BUFFER_BIT);
    m.Draw(s.id);
    glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    CHECK(!pixel[0] && !pixel[1] && !pixel[2]);
    m.DeleteBuffers();
    s.Delete();
}

static void particleInterpolation()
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
    p.CreateParticle(ImVec4(), ImVec4(1,0,0,1), ImVec4(0,0,1,0), ImVec4(), 2, 0, 4);
    const float initial = RegressionAccess::pool(p).front().scaleBirth;
    const auto color = glGetUniformLocation(s.id, "objColor");
    const auto matrix = glGetUniformLocation(s.id, "model");
    CHECK(color >= 0 && matrix >= 0);
    for (float life : {0.75f, 0.5f, 0.25f})
    {
        p.UpdateParticleData(1);
        p.DrawParticle(s.id, parent);
        glm::vec3 rgb;
        glm::mat4 transform;
        glGetUniformfv(s.id, color, glm::value_ptr(rgb));
        glGetUniformfv(s.id, matrix, glm::value_ptr(transform));
        CHECK(glm::length(rgb - glm::vec3(life, 0, 1 - life)) < 1e-5f);
        CHECK(std::abs(glm::length(glm::vec3(transform[0])) - initial * life) < 1e-5f);
    }
    p.End();
    s.Delete();
}
