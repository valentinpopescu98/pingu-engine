# pingu-engine

A real-time 3D graphics engine built from scratch in C++ and OpenGL 3.3 Core, developed over 3 months as a course project during the Computer Graphics, Multimedia and VR master's program at University Politehnica of Bucharest. The engine implements a complete rendering pipeline with its own scene format, scripting system, physics, and editor GUI — no game engine frameworks involved.

---

## Features

### Rendering
- **OpenGL 3.3 Core** rendering pipeline via GLFW3 and GLAD
- **Custom mesh format** — interleaved VBO layout (position + UV + normals + color, 11 floats/vertex) with EBO index buffering
- **Phong illumination model** — ambient, diffuse, and specular components computed per-fragment in GLSL
- **Multi-format texture support** — JPG and PNG via `stb_image`, with configurable wrap modes and mipmap generation
- **3D model import** — OBJ/MTL via Assimp, with full mesh hierarchy and diffuse texture binding

### Scene Management
- **XML scene format** — custom schema with per-object transform (position, rotation, scale), color, texture path, and model path
- **Hierarchical object graph** — parent-child transform inheritance for both `Mesh` and `Model` instances, parsed recursively from XML
- **Frustum culling** — Radar Approach implementation: bounding sphere computed per object (longest axis as radius), tested against camera frustum planes using dot product projections for Z, tangent-derived height for Y, and aspect-ratio-scaled width for X
- **Backface culling** — CCW winding order with `GL_CULL_FACE` enabled

### Particle System
- Configurable birth/death color (interpolated over lifetime), birth/death scale, starting position, speed, and lifetime
- Per-particle VBO creation in the main loop with overloaded `CreateBuffers()` and `Draw()` to avoid model matrix conflicts
- Back-to-front draw order to minimize alpha blending artifacts
- Controlled via Dear ImGui panel at runtime

### Physics
- **AABB collision detection** — bounding sphere intersection test (reuses frustum culling radius logic)
- **Collision resolution** — automatic de-penetration pushes intersecting objects outside each other's bounding volumes

### Saving a level

The first launch starts with the bundled XML example. **Save** or **Ctrl+S** writes
a project copy to `PinguProjects/Default/Scenes/scene.xml` under your home directory.
The engine reopens it on startup. It never writes to the bundled example.
Use **Save** in the toolbar, Hierarchy, Inspector or Project to save the entire scene.
An asterisk in the corner and on Save indicates unsaved edits. Hover Save for errors.
**Ctrl+Z** undoes up to 64 editor operations, including placement and deletion.
**Ctrl+Y** or **Ctrl+Shift+Z** redoes an undone edit. A new edit clears redo.
Inspector transforms update the viewport immediately. Save writes all scene
edits regardless of panel focus. Importing files copies them to Assets immediately.
Undoing a scripted deletion can reload Lua. Text fields keep their own undo.
Returning to the saved scene clears the asterisk. When closing with unsaved edits, choose
**Save & Close**, **Don't Save & Close** to keep the previous file, or **Cancel**
to continue editing. Failed saves leave the editor open.

The project stores the XML hierarchy, names, stable IDs, local transforms,
visibility, lights, tints, attached scripts and relative asset references.
Keep Scenes and Assets together. The packaged models and scripts still need
their original paths. Lua and collision updates do not trigger saves.
Reparenting records the resulting local transform. An invalid scene opens the
demo with saving disabled. Fix or move the invalid file and restart.
If the file changes externally, saving is blocked to protect those changes.

### Hierarchy

Open **Hierarchy** on the toolbar to edit the project scene. The built-in cube, pyramid and particle
system are outside the XML tree.

- Expand branches with the arrows. Select a name to inspect local values and the
  world position and basis vectors. A gold bulb marks a light source.
- Uncheck a row to hide geometry in that branch. Descendants retain their own
  flags. Scripts, collisions and illumination stay active.
- Drag a name onto another name or onto **Scene** to detach to root. The editor
  keeps the world transform, rejecting cycles, singular parents and unsupported
  shear. Escape or release outside a target to cancel.
- The trash icon asks before removing the entire branch, including hidden nodes.
  Deletion ends attached scripts. Lua slots stay reserved until restart. When
  looping through 1 to `engine.count(kind)`, check `engine.exists(kind, i)`
  before reading or writing an object. Accessing a deleted target raises an error.
  F5 skips manifest entries for deleted targets until the scene restarts.

### Project

Toggle **Project** in the toolbar independently of Hierarchy. Use **New folder**,
the folder list, **Up** and **Assets** to navigate. Drop files from the desktop
onto the bottom panel or choose **+** (Import) to browse the filesystem. Type a
directory (including a Windows drive) and press Enter to jump there.

Imports copy regular files into the current folder without overwriting existing
files. The temporary root is `PinguProjects/Default/Assets` under the user's home
directory. Hover **Assets** for its full path. Copies survive restarts. Refresh
after changing files outside the editor. Project selection is tracked in #55.

Drag an OBJ file from Project to one of three destinations.

- **Viewport** shows a translucent preview. The cursor picks the nearest visible
  mesh surface. Empty space uses the ground at Y = -1 or a plane in front of the
  camera when the ground is out of reach. Scroll to rotate around Y in 15 degree
  increments. Hold Ctrl to snap the contact point to a half-unit grid projected
  onto the surface. Release to place or press Esc to cancel. Previews never enter
  the simulation.
- **Hierarchy** creates a child at the selected parent's local origin when
  dropped on its name. Drop on Scene to create a root at the world origin.
  New instances are automatically selected. Save to persist them.
  Parent and descendant models do not push each other apart. Detaching a
  branch restores ordinary collision separation between independent models.
- **Inspector** replaces geometry on the current object.

Select a mesh renderer in Hierarchy, then drag an **IMG** to **Diffuse** or an
**OBJ** to **Geometry** in the Inspector. Reset each slot independently. Overrides
are stored per instance. OBJ imports use triangle geometry and UVs.
Assign an image separately for the entire model. Supported images include PNG,
JPEG, BMP, TGA, PPM and PGM. Assignments are limited to 64 MiB per file and
32 megapixels or the GPU texture limit. Other files are stored without execution
or automatic component creation. Particle asset import is not available yet.

### Inspector

Select an XML object in **Hierarchy** to open its fixed Inspector on the right.
On narrow displays it sits below the tree. Close it with **X** to clear
selection. Photo Mode hides both panels and restores the selection on exit.

- Edit the display name and local visibility without changing the stable ID.
- Drag the X, Y and Z fields or Ctrl-click to type local position, rotation in
  degrees and scale. Reset restores zero position and rotation and unit scale.
  Negative scale is supported. Use visibility to hide an object instead of zero scale.
- Expand **World transform** to read the derived position and basis vectors.
- Edit renderer tint or light color. A marker can follow the light or use its
  own tint. Original asset paths and attached Lua filenames are read-only.
- Edits apply to the live scene after the UI frame. Gameplay scripts and
  collisions can change values again. Restarting restores the authored values.

### Photo Mode

Click **Photo Mode** to freeze world time, Lua callbacks, particle emission and aging,
demo movement and collision response. Hold the right mouse button and use the normal
camera controls to compose a shot. The fixed panel lists WASD, Q/E and Left Shift.
F10 toggles both the panel and toolbar. Esc also works with the HUD hidden and restores the previous panel. Use your platform's
screenshot shortcut. Esc or Exit Photo restores the gameplay camera. F5 is ignored
while frozen. The previous Lua pause state is preserved.

### Scripting

World reads `src/scripts/scripts.txt` relative to the working directory. Launch from the
repository root to edit source files directly. If running a packaged build, edit its own
src/scripts copy (a rebuild may overwrite it). Save and press F5. No restart or C++ build
is needed for Lua code or registrations.

```text
hello.lua
spin.lua mesh 1
spin.lua mesh 2
```

Files live beside the list. Use simple filenames without spaces. Comments start with #.
Each attached instance has a separate state and a self table with kind and index.
A plain filename runs globally without self. Targets use 1-based scene order, so check
indices after reordering the scene. The sample spin.lua rotates its target.
F5 replaces the complete set, resets Lua locals, runs new Init callbacks and keeps the
live scene. A manifest, load or Init error keeps the previous set and staged scene intact.
Update errors after a successful reload disable the failing instance. An empty list unloads all.
Restart the executable to reload the saved scene.

Open **Lua** in the top bar to see the running instances, their targets and the last error.
Start / Reload uses the F5 path. Pause freezes Lua updates only. Step runs one Lua update
using the current frame delta and stays paused. Resume keeps local variables. Stop runs End
and unloads the scripts. A successful reload clears old diagnostics and keeps a paused
session paused. Camera input, rendering and physics continue independently.

Each script has a persistent Lua state. Init runs once, Update receives seconds since the last
frame after camera input and before rendering, and End runs on shutdown in reverse load order.
Only Update is required. Callbacks return nil or a number (ignored for compatibility).
For example, replace hello.lua with this script to move along X for the first two seconds.

```lua
local remaining = 2
function Update(dt)
    local step = math.min(dt, remaining)
    local x, y, z = engine.camera()
    engine.setCamera(x + step, y, z)
    remaining = remaining - step
end
```

- `engine.camera()` reads world coordinates. `engine.setCamera(x, y, z)` accepts finite float-range numbers.
- `engine.resolution()` returns framebuffer width and height. `engine.time()` returns elapsed engine seconds.
- Scripts run in registration order. A successful callback commits frame changes for subsequent scripts.
  A failed load or update reports the file and phase, discards pending frame changes and drops only that script.
### Gameplay bindings

Scene indices start at 1 in the current group order. Use `engine.count(kind)` for
`"mesh"`, `"model"` or `"light"`. Read and write `position`, `rotation` (degrees),
`scale` and `color` (RGB) as triples, and `visible` as a boolean. Visibility only
controls drawing. The current Phong shader uses light 1 even when its geometry is hidden.
Material settings are shared. Geometry bindings transform existing instances, not vertex buffers.

```lua
function Update(dt)
    local x,y,z = engine.get("mesh", 1, "rotation")
    engine.set("mesh", 1, "rotation", x, (y + 60 * dt) % 360, z)
    engine.set("light", 1, "color", 1, 0.7, 0.4)
    engine.material("ambient", 0.2, 0.15, 0.1)
    if engine.keyDown(70) then engine.emit(3) end -- F
end
```

`engine.material(field)` reads ambient, diffuse, specular or shininess. Supply RGB
or a positive shininess value to write. Emission uses the HUD emitter and is capped
at 1000 scripted particles per frame. Key codes are GLFW integers.

For a fork, register C functions before loading scripts with `scripts.Register("jump", jump)`.
See keyDown in World.cpp and include LuaApi.h for the platform Lua headers.
Use `ScriptingSystem::Context(L)` only during the callback. Do not retain references,
throw C++ exceptions through Lua, or hold RAII objects across Lua errors. Only edits
to the staged frame roll back on failure. Native external side effects do not.
Frame staging copies instance properties per script, never meshes or GPU resources.

- Base functions (except load, loadfile and dofile), math, string and table are available. Run trusted code only.
  Calls are synchronous and have no CPU or memory quota.

### Editor GUI
- **Dear ImGui** integrated as a Singleton `GuiDrawer` with `Init()`, `Draw()`, `End()` lifecycle
- Particle System Manager panel — live control of all particle parameters

### Window and input

WindowSystem owns the single GLFW window. Use it on the main thread. WindowSystem installs the
GLFW callbacks once and dispatches events to InputManager and the attached UI adapter.
ImGui receives text and scroll even during UI capture. Its official backend still
samples mouse state during NewFrame and detaches before shutdown. WindowSystem::Size reports
logical dimensions, framebuffer pixels and display scale separately. OpenGL uses the
framebuffer. Mouse look uses logical cursor deltas with no frame-time multiplier.

| Default | Actions |
|---|---|
| Hold right mouse, WASD, Q/E, left Shift | look, forward/back, left/right, descend/rise, fast |
| Arrows, left Ctrl/Space | cubeForward/cubeBack, cubeLeft/cubeRight, cubeDown/cubeUp |
| P, F5 | emit, reload |
| F10, Esc in Photo Mode | toggleHud, exitPhoto |

Register actions after window creation. Bind adds an alternative physical control.
Unbind removes all controls for that action. The manager also accepts mouse button IDs
via InputManager::Mouse. Bindings last for the lifetime of the window.

```cpp
auto& controls = WindowSystem::Input();
controls.Bind("jump", 'J');
controls.Bind("jump", 'K');
```

```lua
function Update(dt)
    if engine.pressed("jump") then engine.emit(12) end
    -- engine.down("jump") is held state. engine.released("jump") checks the last release.
end
```

Legacy engine.keyDown uses numeric key codes. Named queries return false for unknown actions.
InputManager::Consume returns the held state and all transitions since the previous consume.
Keep feeding events when there are zero ticks, and consume once per tick to avoid replaying
edges, scroll, text or motion. The current loop runs one tick per frame. Deliver snapshots
to readers, never share the mutable producer across threads. ImGui capture and focus loss
release held controls. Changing Photo Mode clears pending gameplay input.

### Camera
- FPS-style camera with WASD + mouse look
- Configurable FOV, near/far clip planes, movement speed, and mouse sensitivity
- Pitch clamped to ±85° to prevent gimbal flip
- Right-click to capture mouse; Shift for sprint speed

---

## Architecture

```
Engine          — timing and viewport, forwards startup and shutdown to WindowSystem
WindowSystem    — GLFW callbacks, window, cursor and presentation
InputManager    — action bindings and input snapshots
World           — scene root, owns all objects, runs Lua Init() and Update()
XMLParser       — loads scene from XML, builds object hierarchy
Shader          — compiles and links GLSL vertex + fragment shaders
VAO / VBO / EBO — GPU buffer wrappers
Mesh            — geometry with transform, material, and texture
Model           — Assimp-loaded multi-mesh hierarchy
Texture         — stb_image loader with wrap/mipmap config
Camera          — FPS camera, view/projection matrix, frustum internals
FrustumCulling  — MeshInFrustum() / ModelInFrustum() using Radar Approach
CollisionSystem — bounding sphere intersection + de-penetration
ParticleSystem  — per-particle VBO, lifetime interpolation, back-to-front draw
GuiDrawer       — Dear ImGui Singleton, Particle System Manager panel
ScriptingSystem — persistent Lua states, lifecycle and camera bindings
```

Main loop per frame:
```
BeforeDrawing   — clear color + depth buffers
  Update()      — frustum cull, collision detect, particle update, Lua Update()
  Draw()        — XML scene draw (lights first, then objects), particles, GUI
AfterDrawing    — swap buffers (input is polled before update)
```

---

## Build

**Supported target:** x86_64 (64-bit) Windows and Linux; 32-bit x86 is not supported.

The engine uses C++17 and OpenGL 3.3 Core. GLAD, GLM, Dear ImGui, pugixml and stb are vendored as source/header dependencies. GLFW, Assimp and Lua use **vcpkg-managed dependencies on Windows** (including runtime `.dll` files); Linux uses vendored `.so` files under `deps/linux/x86_64/lib/`. The obsolete committed Windows DLLs and import libraries have been removed (issue #10). The application uses the same libraries conceptually on both systems; their binary formats and transitive dependencies differ.

OpenGL implementation, Mesa/GPU drivers and system runtime libraries are **not** bundled. A working graphical environment and an OpenGL 3.3-capable driver are required to run the editor.

### Ubuntu 22.04 / Linux x86_64

```bash
git clone https://github.com/valentinpopescu98/pingu-engine.git
cd pingu-engine
sudo apt-get update
sudo apt-get install -y build-essential cmake clang-14 libgl1-mesa-dev patchelf
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-14 -DCMAKE_CXX_COMPILER=clang++-14
cmake --build build --parallel 2
./build/bin/pingu-engine
```

The build copies bundled Linux shared libraries to `build/bin/lib/` and configures ELF RUNPATH via `patchelf` to locate direct and transitive dependencies without `LD_LIBRARY_PATH`. For normal GUI operation, run from `build/bin` (or ensure resources are accessible relative to the current working directory).

### Windows x86_64

Install CMake, Ninja, Visual Studio C++ build tools, Clang/LLVM (`clang-cl`), and vcpkg. The root `vcpkg.json` declares the Windows-only dependencies (GLFW, Assimp, Lua) and fixes the registry baseline. For reproducibility, use the **same vcpkg tool commit** as CI: `0c2a9ace1964b818b15f7ae50ba1c42404918a7b`. Set `VCPKG_ROOT` to your vcpkg checkout, then run from a Visual Studio developer shell.

```powershell
git clone https://github.com/valentinpopescu98/pingu-engine.git
cd pingu-engine
git -C "$env:VCPKG_ROOT" fetch origin 0c2a9ace1964b818b15f7ae50ba1c42404918a7b
git -C "$env:VCPKG_ROOT" checkout --detach 0c2a9ace1964b818b15f7ae50ba1c42404918a7b
& "$env:VCPKG_ROOT/bootstrap-vcpkg.bat" -disableMetrics
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --parallel 2
.\build\bin\pingu-engine.exe
```

CMake manifest-mode configuration installs packages in the project-local `build/vcpkg_installed/` directory (ignored by Git); a separate `vcpkg install` command is not required. The manifest and pinned registry select the dependency graph; the pinned vcpkg tool commit ensures CI and local builds use the same port definitions. Exact binary hashes can still differ with compiler/SDK/toolchain updates.

Run the configure/build commands from a developer shell with the Visual Studio linker and Windows SDK available. The required DLLs and runtime resources are copied beside the executable. For Visual Studio or other multi-config generators, the output location can vary.

### CI and portability

GitHub Actions builds Windows 2022 and Ubuntu 22.04 in Debug and Release, then runs the **same Ubuntu 22.04 Release executable** on Ubuntu 24.04, Fedora 44 and a dated Arch Linux container. Windows Server 2025 separately checks that the Windows Server 2022 Release artifact's bundled DLLs load. Smoke tests create a GLFW window and OpenGL context using Xvfb and Mesa software rendering; they do **not** render a full scene or validate every engine subsystem.

Linux bundled binaries were matched by SHA-256 to Ubuntu 22.04 packages (`libglfw3`, `libassimp5`, `liblua5.4-0`, `libdraco4`, `libminizip1`) during the initial audit. The build packages Ubuntu copyright files and provenance records; Windows binaries come from pinned vcpkg ports, with installed-package inventories and per-port copyright notices. The obsolete committed Windows DLLs were removed.

### Third-party licenses and provenance

Pingu Engine is MIT-licensed; bundled dependencies retain their own license terms. Windows builds use pinned vcpkg packages and collect installed-package copyright notices, package inventories and DLL hashes. Linux builds bundle the corresponding Ubuntu 22.04 package copyright notices and shared-library hashes. See [third-party license inventory](third_party/licenses/README.md) for the verified package provenance and redistribution notices.

**Future x86 (32-bit) builds:** Not implemented. The intended future interface is x86_64 by default and explicit x86 selection only once matching 32-bit Windows/Linux dependencies and CI tests exist. A CMake flag alone cannot make the current 64-bit binaries compatible with x86.

**Portability scope:** x86_64 only. Fedora and Arch images are pinned to a release/snapshot tag, but package-manager updates may still change installed dependencies. The smoke tests demonstrate initialization, not a guarantee of compatibility with every distribution or GPU.

---

## Scene Format

Only XML v2 is supported. Start with [the runnable demo](src/xml/scene.xml).
Every gameObject has a unique nonblank id and an optional display name.
Use children for ordered nesting, up to 256 levels. Empty nodes act as groups.

```xml
<scene version="2">
  <gameObject id="rig" name="Lamp rig">
    <transform><position x="0" y="1" z="-5"/></transform>
    <children>
      <gameObject id="lamp">
        <components>
          <light><color r="1" g="0.8" b="0.4"/></light>
          <meshRenderer model="resources/models/sphere.obj"/>
          <script path="spin.lua"/>
        </components>
      </gameObject>
    </children>
  </gameObject>
</scene>
```

Position and rotation (degrees) default to zero, scale to one. Each vector
requires x, y and z. World matrices compose parent × local each update.
An optional visible="false" hides descendant geometry while preserving its
own flags and illumination. A light works without geometry. Its marker follows
the light color unless the renderer supplies its own color. Only the first
light drives the current material shader. With no lights it uses ambient only.

Scripts live alongside scripts.txt and load after manifest entries on startup
and reload. Attach each filename once per target. XML instances expose self.id
and the resolved self.kind and self.index. A light with a marker belongs to
the light group, other renderers to model, and empty nodes to group.
Lua positions are world coordinates. Rotation and scale are local. A singular
parent prevents world position edits until its transform becomes invertible.
Restart after changing the active project XML. F5 reloads Lua using the current attachments.

---

## Tech Stack

| Layer | Technology |
|---|---|
| Language | C++17 |
| Graphics API | OpenGL 3.3 Core |
| Windowing | GLFW3 |
| GL Loader | GLAD |
| Math | GLM |
| Model Import | Assimp (OBJ/MTL) |
| Textures | stb_image |
| GUI | Dear ImGui |
| XML | pugixml |
| Scripting | Lua 5.4.4 |

---

## Academic Context

Course project — Computer Graphics, Multimedia and VR M.Sc. program, Faculty of Automatic Control and Computers, University Politehnica of Bucharest (2020–2022). Built in 3 months.

The companion project [deepfake-animator](https://github.com/valentinpopescu98/deepfake-animator) — a deepfake-driven educational animation generator built on First Order Model — was the M.Sc. dissertation project from the same program (grade 10/10).

## Contributing

See the [contribution guide](CONTRIBUTING.md) before opening a pull request.
External contributions require a [Contributor License Agreement](CLA.md) that permits
commercial relicensing while contributors keep ownership. Pingu Engine remains MIT-licensed.

### Material maps

For a mesh renderer with a texturePath, each Assimp mesh uses its own material.
The Phong shader supports one image per slot on UV set 0.

| Inspector slot | Input | Effect |
|---|---|---|
| Diffuse | map_Kd | Base color and alpha |
| Specular | map_Ks | RGB highlight strength |
| Normal | Tangent-space RGB, positive Y | Surface orientation |
| Height | Red channel of bump or displacement | Bump shading without moving vertices |

The OBJ importer treats bump filenames containing normal or _nrm as normal maps
(for example the bundled backpack). Other bump files use height. Explicit normal
maps take precedence. Missing or degenerate UVs disable normal and bump effects.
Texture references must be relative to the configured texture directory.

Drag an image from Project onto Diffuse or expand Material maps in the Inspector
for the additional slots on a lit mesh. An override affects all meshes in the
selected renderer. Reset restores each mesh's imported map. Save persists
diffuseAsset, specularAsset, normalAsset and heightAsset relative to Assets.
Light markers use only diffuse. Project OBJ drops load geometry and use the
Inspector for images. They do not automatically import adjacent MTL files.
