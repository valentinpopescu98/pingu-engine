void RegressionAccess::placement()
{
    fs::remove_all("placement-test");
    World w;
    w.project.files = ProjectFiles(fs::absolute("placement-test/Assets"));
    CHECK(w.project.files.Open({}));
    writeFile("shape.obj","v -1 -1 0\nv 1 -1 0\nv 0 1 0\nf 1 2 3\n");
    CHECK(w.project.files.Import("shape.obj"));
    writeFile("scene.xml", R"(<scene version="2">
        <gameObject id="placed-1"><transform><position x="4" y="0" z="0"/></transform></gameObject>
        <gameObject id="second"><children><gameObject id="child"/></children></gameObject>
    </scene>)");
    fs::create_directories("src/xml");
    fs::copy_file("scene.xml","src/xml/scene.xml",fs::copy_options::overwrite_existing);
    CHECK(w.project.scene.Open(w.parser,w.project.files,0));
    w.parser.CreateModels(w.modelLights, w.modelObjects);
    CHECK(w.lightShader.Create(asset("src/shaders/light.vert").c_str(),asset("src/shaders/light.frag").c_str()));
    w.view = glm::mat4(1);
    w.projection = glm::perspective(glm::radians(90.f), 1.f, .1f, 20.f);
    auto& preview = w.placement;
    std::string error;
    CHECK(preview.Begin(w.project.files,"shape.obj",w.parser.generation,error));
    std::vector<Mesh> surfaces(3);
    for (int i = 0; i < 3; ++i)
    {
        auto& m = surfaces[i];
        m.vertices.resize(3);
        m.vertices[0].coords = {-2,-2,0};
        m.vertices[1].coords = {2,-2,0};
        m.vertices[2].coords = {0,2,0};
        m.indices = {0,1,2};
        m.position = {0,0,float(i-4)};
        m.rotation = glm::vec3(0);
        m.scale = glm::vec3(1);
    }
    for (auto& m : surfaces) m.UpdateBounds();
    surfaces[2].visible = false;
    preview.Aim({400,300},{800,600},w.view,w.projection,surfaces,{}, {},false);
    CHECK(std::abs(preview.Preview().position.z+3) < 1e-4f);
    preview.Aim({400,450},{800,600},w.view,w.projection,{}, {}, {},false);
    CHECK(std::abs(preview.Preview().position.y) < 1e-4f);
    CHECK(std::abs(preview.Preview().position.z+2) < 1e-4f);
    CHECK(w.parser.Place(preview, "missing", w.modelLights, w.modelObjects, error).empty());
    CHECK(w.modelObjects.empty());
    preview.Cancel();

    GuiDrawer::Init();
    GuiDrawer::Draw();
    glViewport(0,0,64,64);
    glClearColor(0,0,0,1);
    auto& io = ImGui::GetIO();
    auto frame = [&](float x, float y, bool down) {
        io.DisplaySize = {800,600};
        io.MousePos = {x,y};
        io.MouseDown[0] = down;
        io.DeltaTime = 1.f / 60;
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        ImGui::NewFrame();
        GuiDrawer::BuildHud(nullptr,*w.input,&w.hierarchy,&w.project);
        w.UpdatePlacement();
        ImGui::Render();
    };
    w.project.Toggle();
    frame(0,0,false);
    auto start = [&] {
        auto* panel = ImGui::FindWindowByName("##Project");
        CHECK(panel && panel->Active);
        const float y = panel->DC.ChildWindows[1]->DC.CursorPosPrevLine.y + 9;
        frame(310,y,false);
        frame(310,y,true);
        frame(340,y,true);
        CHECK(ImGui::GetDragDropPayload() && ImGui::GetDragDropPayload()->IsDataType("PINGU_OBJ"));
    };
    start();
    frame(400,300,true);
    CHECK(preview.Active() && w.modelObjects.empty() && w.parser.nodes.size() == 3);
    unsigned char pixel[4]{};
    glReadPixels(32,32,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    CHECK(pixel[1] > 90 && pixel[1] < 150);
    GLboolean depth;
    glGetBooleanv(GL_DEPTH_WRITEMASK,&depth);
    CHECK(depth && !glIsEnabled(GL_BLEND));
    const auto escape = ImGui::GetKeyIndex(ImGuiKey_Escape);
    io.KeysDown[escape] = true;
    frame(400,300,true);
    io.KeysDown[escape] = false;
    frame(400,300,true);
    frame(400,300,false);
    CHECK(!preview.Active() && w.modelObjects.empty());

    start();
    io.MouseWheel = 1;
    io.KeyCtrl = true;
    frame(445,300,true);
    CHECK(preview.Active() && preview.Preview().rotation.y == 15);
    CHECK(std::abs(preview.Preview().position.x - .5f) < 1e-4f);
    const auto pose = preview.Preview().position;
    frame(445,300,false);
    io.KeyCtrl = false;
    CHECK(!preview.Active() && w.modelObjects.size() == 1 && w.parser.nodes.size() == 4);
    CHECK(w.hierarchy.HasSelection() && w.hierarchy.selection == "placed-2");
    CHECK(w.modelObjects[0].position == pose && w.modelObjects[0].rotation.y == 15);
    CHECK(w.modelObjects[0].color == glm::vec3(1));
    frame(0,0,false);
    CHECK(ImGui::FindWindowByName("##Inspector") && ImGui::FindWindowByName("##Inspector")->Active);
    start();
    frame(145,134,true);
    frame(145,134,false);
    CHECK(w.modelObjects.size() == 2 && w.hierarchy.selection == "placed-3");
    CHECK(w.parser.nodes[1].parent == 0 && w.parser.nodes[1].id == "placed-3");
    CHECK(w.parser.nodes[2].children.front() == 3 && w.parser.nodes[3].parent == 2);
    CHECK(w.modelObjects[1].position == glm::vec3(4,0,0));
    CHECK(w.parser.Find("placed-2")->slot == 0);
    CHECK(w.Undo() && !w.parser.Find("placed-3") && !w.modelObjects[1].alive);
    CHECK(w.Redo() && w.parser.Find("placed-3") && w.modelObjects[1].alive);
    CHECK(w.project.scene.Dirty() && w.project.scene.Save(w.parser));
    XmlParser restored;
    SceneStore reopened;
    CHECK(reopened.Open(restored, w.project.files, 0));
    std::vector<Model> lights, objects;
    CHECK(restored.CreateModels(lights, objects, 0, &w.project.files));
    CHECK(objects.size() == 2 && restored.Find("placed-3")->parent == 0);
    CHECK(restored.Find("placed-2")->local.position == pose);
    for (auto& m : objects)
    {
        CHECK(!meshes(m).empty());
        m.DeleteBuffers();
    }
    w.CaptureFrame();
    CHECK(w.frame.models.size() == 2);
    start();
    frame(550,222,true);
    frame(550,222,false);
    CHECK(w.hierarchy.pending && w.hierarchy.pending->changes.assetKind == AssetKind::Geometry);
    CHECK(w.modelObjects.size() == 2);
    // Stale scene and release outside the viewport must not create another instance.
    w.hierarchy.pending.reset();
    start();
    frame(420,250,true);
    CHECK(preview.Active());
    frame(-10,-10,false);
    CHECK(!preview.Active() && w.modelObjects.size() == 2);
    CHECK(preview.Begin(w.project.files,"shape.obj",w.parser.generation-1,error));
    CHECK(w.parser.Place(preview, std::nullopt, w.modelLights, w.modelObjects, error).empty());
    preview.Cancel();
    writeFile("surface.ppm", "P6\n1 1\n255\nabc");
    CHECK(w.project.files.Import("surface.ppm"));
    SceneEdit material{SceneEdit::Kind::Inspect, w.parser.generation, "placed-3", {}};
    material.changes.assetKind = AssetKind::Image;
    material.changes.slot = MapSlot::Normal;
    material.changes.assetPath = "surface.ppm";
    CHECK(w.Edit(material) && w.project.scene.Dirty());
    CHECK(w.Undo() && !w.project.scene.Dirty());
    CHECK(w.Redo() && w.parser.Find("placed-3")->renderer->images[2] == "surface.ppm");
    CHECK(w.Undo() && !w.project.scene.Dirty());
    // A child at local zero must not continuously push its own parent away.
    CHECK(preview.Begin(w.project.files,"shape.obj",w.parser.generation,error));
    const auto child = w.parser.Place(preview, "placed-3", w.modelLights, w.modelObjects, error);
    CHECK(!child.empty());
    const auto before = w.modelObjects[1].position;
    for (int i = 0; i < 3; ++i) w.ResolveCollisions();
    CHECK(w.modelObjects[1].position == before && w.modelObjects[2].position == before);
    CHECK(w.parser.Apply({SceneEdit::Kind::Move,w.parser.generation,child,{}},
                         w.modelLights,w.modelObjects,w.scripts,w.frame,error));
    w.ResolveCollisions();
    CHECK(w.modelObjects[1].position != w.modelObjects[2].position);
    auto& store = w.project.scene;
    store.Changed(w.parser);
    CHECK(store.Dirty());
    const auto path = store.Path().u8string();
    const auto original = Utils::GetFileContents(path.c_str());
    auto choose = [&](int index) {
        WindowSystem::RequestClose();
        CHECK(!w.GuardClose() && store.closing && !WindowSystem::ShouldClose());
        frame(0,0,false);
        frame(0,0,false);
        auto* dialog = ImGui::FindWindowByName("Unsaved changes");
        CHECK(dialog && dialog->Active);
        const char* labels[] = {"Save & Close", "Don't Save & Close", "Cancel"};
        const auto& style = ImGui::GetStyle();
        float x = dialog->Pos.x + style.WindowPadding.x + 8;
        for (int i = 0; i < index; ++i)
            x += ImGui::CalcTextSize(labels[i]).x + 2 * style.FramePadding.x + style.ItemSpacing.x;
        const float y = dialog->DC.CursorPosPrevLine.y + 9;
        frame(x,y,false);
        frame(x,y,true);
        frame(x,y,false);
    };
    choose(2);
    CHECK(!store.closing && !w.GuardClose() && store.Dirty() && !store.Update(w.parser));
    CHECK(Utils::GetFileContents(path.c_str()) == original);
    choose(1);
    CHECK(w.GuardClose() && !store.Update(w.parser));
    CHECK(Utils::GetFileContents(path.c_str()) == original);
    store.discardAndClose = false;
    choose(0);
    CHECK(store.closing && store.Update(w.parser) && !store.Dirty());
    CHECK(Utils::GetFileContents(path.c_str()) != original);
    WindowSystem::RequestClose();
    CHECK(w.GuardClose());
    WindowSystem::CancelClose();
    for (auto& m : w.modelObjects) m.DeleteBuffers();
    w.lightShader.Delete();
    GuiDrawer::End();
}
