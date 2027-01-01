#include "World.h"
#include <algorithm>
#include "imgui/imgui_internal.h"

#include "LuaApi.h"
#include "WindowSystem.h"

namespace
{
    // Example extension registered by the game, outside the script manager.
    int keyDown(lua_State* L)
    {
        const auto key = luaL_checkinteger(L, 1);
        if (key < 0 || key > 348) return luaL_error(L, "expected a legacy key code");
        const auto& input = ScriptingSystem::Context(L).input;
        lua_pushboolean(L, input && input->keys.count(static_cast<int>(key)));
        return 1;
    }

    template<bool (InputSnapshot::*Query)(const std::string&) const>
    int action(lua_State* L)
    {
        const auto* name = luaL_checkstring(L, 1);
        const auto& input = ScriptingSystem::Context(L).input;
        const bool result = input && ((*input).*Query)(name);
        lua_pushboolean(L, result);
        return 1;
    }
}

void World::CaptureFrame()
{
    frame.input = input;
    frame.camera = camera.position;
    frame.delta = Engine::deltaTime;
    frame.elapsed = gameTime;
    frame.width = Engine::resX;
    frame.height = Engine::resY;
    auto capture = [](const auto& source, auto& target) {
        target.clear();
        target.reserve(source.size());
        for (const auto& item : source)
            target.push_back({item.position, item.rotation, item.scale, item.color, item.visible});
    };
    capture(meshObjects, frame.meshes);
    capture(modelObjects, frame.models);
    capture(modelLights, frame.lights);
    capture(parser.groups, frame.groups);
    for (size_t i = 0; i < modelObjects.size(); ++i) frame.models[i].alive = modelObjects[i].alive;
    for (size_t i = 0; i < modelLights.size(); ++i) frame.lights[i].alive = modelLights[i].alive;
    for (size_t i = 0; i < parser.groups.size(); ++i) frame.groups[i].alive = parser.groups[i].alive;
}

void World::ApplyFrame()
{
    camera.position = frame.camera;
    auto apply = [](const auto& source, auto& target) {
        if (source.size() != target.size()) return;
        for (size_t i = 0; i < source.size(); ++i)
        {
            target[i].position = source[i].position;
            target[i].rotation = source[i].rotation;
            target[i].scale = source[i].scale;
            target[i].color = source[i].color;
            target[i].visible = source[i].visible;
        }
    };
    apply(frame.meshes, meshObjects);
    apply(frame.models, modelObjects);
    apply(frame.lights, modelLights);
    apply(frame.groups, parser.groups);
    parser.Sync(modelLights, modelObjects);
}

void World::ScriptControl(ScriptingSystem::Command action)
{
    if (!scripts.Control(action, "src/scripts/scripts.txt", frame, parser.attachments))
        std::cerr << scripts.Error() << '\n';
}

bool World::Init(const ProjectFiles::Path& assets)
{
    project.files = ProjectFiles(assets);
	gameTime = 0;
	frozen = false;
	// Set origin
	origin.position = glm::vec3(0.0f, 0.0f, 0.0f);
	origin.rotation = glm::vec3(0.0f, 0.0f, 0.0f);
	origin.scale = glm::vec3(1.0f, 1.0f, 1.0f);

	// Supports: texture_diffuse, texture_specular, texture_normal, texture_height
	std::vector<TextureStruct> defaultTexture
	{
		{ "texture_diffuse", "resources/textures/default.png" }
	};

	std::vector<TextureStruct> noiseTexture
	{
		{ "texture_diffuse", "resources/textures/noise.png" }
	};

	// Validate the scene before allocating GPU resources.
	if (!project.scene.Open(parser, project.files, static_cast<GLuint>(defaultTexture.size() + noiseTexture.size())))
		return false;

	// Create shaders
	if (!lightShader.Create("src/shaders/light.vert", "src/shaders/light.frag"))
		return false;
	if (!objectShader.Create("src/shaders/object.vert", "src/shaders/object.frag"))
	{
		lightShader.Delete();
		return false;
	}

	// Initialize camera
	camera.Init(Engine::resX, Engine::resY, glm::vec3(0.0f, 0.0f, 0.0f), 70.0f, 0.1f, 20.0f);

	// Initialize 1000 particles
	particleSystem.Init(1000);

	// Create meshes
	meshObjects.push_back(Mesh());
	meshObjects[0].CreateBuffers(Utils::cubeVertices, Utils::cubeIndices, defaultTexture,
		origin, glm::vec3(0.0f, 0.0f, -2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	meshObjects.push_back(Mesh());
	meshObjects[1].CreateBuffers(Utils::pyramidVertices, Utils::pyramidIndices, noiseTexture,
		meshObjects[0], glm::vec3(2.0f, 0.0f, -2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f), glm::vec3(0.0f, 1.0f, 1.0f));

	// Texture setup writes sampler uniforms to the current program.
	objectShader.Use();
	if (!meshObjects[0].CreateTextures(objectShader.id, 0, GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT))
		std::cerr << "[WARNING] [World] Drawing the cube without " << defaultTexture.front().path << '\n';
	if (!meshObjects[1].CreateTextures(objectShader.id, meshObjects[0].textures.size(), GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT))
		std::cerr << "[WARNING] [World] Drawing the pyramid without " << noiseTexture.front().path << '\n';

	// Create models
	if (!parser.CreateModels(modelLights, modelObjects, objectShader.id, &project.files))
    {
        project.scene.warning = parser.assetWarning;
        std::cerr << parser.assetWarning;
    }

	// Initialize GUI
	GuiDrawer::Init();

	// Scripts are optional. A broken script should not stop the renderer.
	scripts.Register("keyDown", keyDown);
    scripts.Register("down", action<&InputSnapshot::Down>);
    scripts.Register("pressed", action<&InputSnapshot::Pressed>);
    scripts.Register("released", action<&InputSnapshot::Released>);
	CaptureFrame();
	ScriptControl(ScriptingSystem::Command::Reload);
	ApplyFrame();

	return true;
}

void World::End()
{
    ClearHistory(history);
    ClearHistory(future);
    placement.Cancel();
	CaptureFrame();
	if (!scripts.End(frame))
		std::cerr << scripts.Error() << '\n';
	GuiDrawer::End();
	particleSystem.End();

	for (Mesh& meshObject : meshObjects)
	{
		meshObject.DeleteBuffers(); // Delete buffers
		meshObject.DeleteTextures(); // Delete textures
	}

	for (Model& modelLight : modelLights)
	{
		if (modelLight.alive) modelLight.DeleteBuffers(); // Delete buffers
		modelLight.DeleteTextures(); // Delete textures
	}
	for (Model& modelObject : modelObjects)
	{
		if (modelObject.alive) modelObject.DeleteBuffers(); // Delete buffers
		modelObject.DeleteTextures(); // Delete textures
	}

	// Delete shaders
	lightShader.Delete();
	objectShader.Delete();
}

void World::BeforeUpdate()
{
    const auto& io = ImGui::GetIO();
    input = std::make_shared<InputSnapshot>(
        WindowSystem::Poll(io.WantCaptureKeyboard, io.WantCaptureMouse || hierarchy.Dragging() || placement.Active(), GuiDrawer::PhotoMode()));
    Engine::RefreshViewport();
    GuiDrawer::ClearScene();
    auto& eye = ViewCamera();
    if (!placement.Active()) eye.TreatInputs(*input, Engine::deltaTime);
}

Camera& World::ViewCamera()
{
    if (GuiDrawer::PhotoMode() && !frozen)
    {
        photoCamera.Init(Engine::resX, Engine::resY, camera.position, camera.fovY,
                         camera.nearPlane, camera.farPlane);
        photoCamera.forward = camera.forward;
    }
    frozen = GuiDrawer::PhotoMode();
    return frozen ? photoCamera : camera;
}

void World::Simulate()
{
	if (frozen) return;
	gameTime += Engine::deltaTime;
	CaptureFrame();
	if (input->Pressed("reload")) command = ScriptingSystem::Command::Reload;
	if (command != ScriptingSystem::Command::Idle) ScriptControl(command);
	command = ScriptingSystem::Command::Idle;
	if (!scripts.Update(frame))
		std::cerr << scripts.Error() << '\n';
	ApplyFrame();

    // Demo object movement is independent of camera controls.
    if (!meshObjects.empty())
        meshObjects.front().position += 5.f * float(Engine::deltaTime) *
            (float(input->Axis("cubeBack", "cubeForward")) * camera.forward +
             float(input->Axis("cubeLeft", "cubeRight")) * camera.right +
             float(input->Axis("cubeDown", "cubeUp")) * camera.up);

	// Scripts use the same emitter as the P shortcut.
	const int count = frame.emit + (input->Down("emit") || input->Pressed("emit") ? 5 : 0);
	frame.emit = 0;
	for (int i = 0; i < count; ++i)
		particleSystem.CreateParticle(GuiDrawer::particlePosition, GuiDrawer::particleColorBirth, GuiDrawer::particleColorDeath,
			GuiDrawer::particleSpeed, GuiDrawer::particleScaleBirth, GuiDrawer::particleScaleDeath, GuiDrawer::particleLifeTime);
	particleSystem.UpdateParticleData(Engine::deltaTime); // Update particle data

}

void World::Update()
{
	Simulate();
	auto& eye = frozen ? photoCamera : camera;
	eye.UpdateMatrices(view, projection);

	const Culler frustum(projection * view);

	// RENDER LIGHT SOURCES SECTION
	lightShader.Use(); // Use light source's shaders
	lightShader.InitMatrices(view, projection); // Send view and projection matrix to light source's shaders

	// Draw all lights of type MODEL from the XML
	for (Model& modelLight : modelLights)
	{
		if (modelLight.visible) modelLight.Draw(lightShader.id, &frustum);
	}

	// RENDER NORMAL OBJECTS SECTION
	objectShader.Use(); // Use object's shader
	// Send material data to object's shaders
	const auto light = std::find_if(modelLights.begin(), modelLights.end(), [](const Model& m) { return m.alive; });
	if (light == modelLights.end())
		objectShader.InitMaterial(eye.position + glm::vec3(0, 1, 0), glm::vec3(1), eye.position,
			frame.ambient, glm::vec3(0), glm::vec3(0), frame.shininess);
	else
		objectShader.InitMaterial(light->position, light->color, eye.position,
			frame.ambient, frame.diffuse, frame.specular, frame.shininess);
	objectShader.InitMatrices(view, projection); // Send view and projection matrix to object's shaders

	// Draw all objects of type MESH from the local buffers
	for (Mesh& meshObject : meshObjects)
	{
		const auto transform = Mesh::Transform(meshObject.position, meshObject.rotation, meshObject.scale);
		if (meshObject.visible && frustum.Visible(meshObject, transform))
			meshObject.Draw(objectShader.id, transform, meshObject.color);
	}

	// Draw all objects of type MODEL from the XML
	for (Model& modelObject : modelObjects)
	{
		if (modelObject.visible) modelObject.Draw(objectShader.id, &frustum);
	}

	// Draw all objects of type MESH from the local buffers created in the particle system
	particleSystem.DrawParticle(objectShader.id, origin);

	// Draw GUI
	GuiDrawer::BeginFrame();
    command = GuiDrawer::BuildHud(&scripts, *input, &hierarchy, &project);
    UpdatePlacement();
    const auto widget = ImGui::GetActiveID();
    const bool allowHistory = !project.scene.closing && !ImGui::GetIO().WantTextInput &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
        !GuiDrawer::PhotoMode() && !placement.Active();
    GuiDrawer::EndFrame();
    if (!history.empty() && history.back().widget != widget) history.back().widget = 0;
    if (hierarchy.pending)
    {
        Edit(*hierarchy.pending, widget);
        hierarchy.pending.reset();
    }
    else if (allowHistory && input->undoScene) Undo();
    else if (allowHistory && input->redoScene) Redo();
    if (project.scene.Update(parser))
    {
        if (!history.empty()) history.back().widget = 0;
        if (project.scene.closing) WindowSystem::RequestClose();
    }
}

void World::AfterUpdate()
{
	WindowSystem::Present();
	glFlush(); // Empties buffers - improves performance
}

void World::ResolveCollisions()
{
    // The toolbar can toggle during rendering. Skip both transition edges.
    if (!frozen && !GuiDrawer::PhotoMode())
    {
        CollisionManager::Uncollide(meshObjects, modelObjects);
        parser.Sync(modelLights, modelObjects);
    }
}

void World::Run()
{
	Engine::previousTime = WindowSystem::Time();
	// Loop until window is closed
	while (!GuardClose())
	{
		Engine::SetTimeValues();
		BeforeUpdate();
		Update();
		AfterUpdate();

		ResolveCollisions();
		Engine::CheckErrorCodes(); // Check for GLAD error codes
	}
}

void World::UpdatePlacement()
{
    const auto& io = ImGui::GetIO();
    const auto* payload = ImGui::GetDragDropPayload();
    if (!payload || !payload->IsDataType("PINGU_OBJ") || !input->focused ||
        GuiDrawer::PhotoMode() || !project.open || io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0)
    {
        if (!placement.Asset().empty()) placement.Cancel();
        return;
    }
    const bool released = ImGui::IsMouseReleased(0);
    const auto mouse = io.MousePos;
    const bool viewport = mouse.x >= 0 && mouse.y >= 38 && mouse.x < io.DisplaySize.x &&
        mouse.y < io.DisplaySize.y && !ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow |
        ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (!viewport && !hierarchy.assetParent)
    {
        if (released) placement.Cancel();
        return;
    }

    const std::string path = static_cast<const char*>(payload->Data);
    if (placement.Asset() != path)
        placement.Begin(project.files, path, parser.generation, project.files.status);
    if (!placement.Active() || placement.Generation() != parser.generation)
    {
        if (released) placement.Cancel();
        return;
    }
    if (!hierarchy.assetParent)
    {
        placement.Rotate(io.MouseWheel);
        placement.Aim({mouse.x, mouse.y}, {io.DisplaySize.x, io.DisplaySize.y}, view, projection,
                      meshObjects, modelObjects, modelLights, io.KeyCtrl);
        lightShader.Use();
        lightShader.InitMatrices(view, projection);
        placement.Draw(lightShader.id);
    }
    if (!released) return;
    const auto id = parser.Place(placement, hierarchy.assetParent, modelLights, modelObjects, project.files.status);
    if (id.empty()) { placement.Cancel(); return; }
    HistoryEntry added;
    added.id = id;
    added.generation = parser.generation;
    added.placed = true;
    Record(std::move(added));
    hierarchy.Reveal(id);
    GuiDrawer::ShowHierarchy();
}

bool World::GuardClose()
{
    if (project.scene.discardAndClose) return true;
    if (!WindowSystem::ShouldClose()) return false;
    if (!project.scene.Dirty()) return true;
    WindowSystem::CancelClose();
    project.scene.closing = true;
    return false;
}
