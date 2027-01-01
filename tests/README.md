# Runtime regressions

Use the engine's normal toolchain and add `-DBUILD_TESTING=ON` at configure time. For a Linux machine with OpenGL 3.3, Xvfb and xauth:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DPINGU_GL_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build -C Debug -L cpu --output-on-failure --no-tests=error
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a ctest --test-dir build -C Debug -L gl --output-on-failure --no-tests=error
```

On Windows use the existing vcpkg configuration with BUILD_TESTING enabled. Run the CPU command above with the chosen configuration. Enable PINGU_GL_TESTS on a desktop with a suitable driver and run the GL command without Xvfb. See the regression artifacts in Actions for JUnit reports.

Each case runs in its own process. The read-only lua case runs from the packaged directory. Fixtures use isolated writable directories. Tests use the same object files as the executable. CHECK throws in Debug and Release. The test binary stays outside the release artifacts. RegressionAccess inspects state, invokes one frame and supplies a shader ID for the isolated material test.

| Area | Tested | Remaining |
|---|---|---|
| CPU | Collision direction, coincident centers, camera matrices, translated frustum, geometry indices, random bounds, particle wrapping and expiry | Interactive input (#36) |
| Files and scripting | Binary reads and errors, XML v2 validation, graph and script attachments, missing scene startup, Lua demo calls, PNG decoding | Full scene validation, atomic reload (#31) |
| GL | Buffer lifetime, cull state, GLSL failure paths, Phong pixel samples, OBJ import, texture readback and mipmaps, particle reuse, ImGui frame | Texture ownership and materials, transparency, GPU leak checks (#28, #32, #35, #37) |

Linux CI uses software rendering. Windows CI runs CPU cases and separately checks DLL loading. The existing compatibility jobs still test packaged outputs. Interactive input, native GPU drivers, performance and leak detection need additional coverage. Related work in #12 and #18.

## Project regressions

* scene_store covers manual saves, drag undo and redo, hierarchy restoration, saved-state comparisons, startup, preservation of authored values, malformed XML and external edits. Placement tests exercise all three close choices. Placement and rendering tests reload models and overrides from isolated project directories.

* project_files checks persistent copies, duplicate imports, traversal and symlinks.
* placement checks surface picking, grid snapping, preview pixels, cancellation, insertion, stable slots, parent transforms and Inspector routing.
* project_hud drives the toolbar, desktop drop routing, ImGui drag to the Inspector and Photo Mode.
* project_rendering samples pixels after replacement, rejection and reset of diffuse images and OBJ geometry.

## Scene regressions

* scene_edits verifies world-preserving moves, rejection without mutation, inherited visibility, stale scene handles, child-first deletion, surviving Lua targets and atomic Inspector edits on nested transforms.
* hierarchy_pixels checks actual light marker pixels and a surviving instance of the same asset after deletion. It also checks light color, independent marker tint, relinking and mesh tint.
* hierarchy_hud drives ImGui with mouse transitions for selection, collapse, visibility, drag, delete confirmation, Photo Mode restoration, Inspector placement at two widths and text input.

* CPU on both platforms checks the demo scene's model files with Assimp and resolves diffuse images through stb. The counts lock in the current demo content. Update these expectations when intentionally changing the demo.
* Linux GL tests use real XML, OBJ and MTL files. They check nested and sibling transforms, matrix values read back after drawing and collision separation, material uniforms across draws, per-mesh textures, and ambient-only rendering with an empty scene and one hidden demo frame through World initialization, update, GUI and shutdown.
* The demo case copies assets to its own working directory. Delete the corresponding tests/work directory in the build tree before rerunning after resource removals.

### Reading known failures

One case can return 77 for a recognized defect. CTest records them as skipped, never passed. Other mismatches and unexpected remaining GL errors fail normally. With the environment variable PINGU_STRICT set, these reproductions also fail. Once a fix lands, remove the corresponding exception and skip property.

| Case | Current reproduction |
|---|---|
| mesh_materials | #32 both meshes use the first diffuse map instead of separate maps |

Run the strict cases with diagnostics on Linux:

```sh
PINGU_STRICT=1 LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a ctest --test-dir build -L gl -V
```

## Runtime regressions

27 CPU and 33 GL cases in total. The known material failure above remains isolated.
The runtime cases add the following checks.

* CPU checks all six frustum planes, a turned camera and aspect changes, unequal collision radii, particle integration and Lua recovery after malformed input and a missing function.
* GL checks context recreation, idle input, clock bookkeeping, recovery from missing and empty OBJ files, grayscale row orientation, light shader pixels and particle RGB and scale interpolation. Clock checks use GLFW time reads instead of sleep thresholds. Particle tests use sampled starting values.
* `texture_rows` checks missing and invalid files and reads back 3×2 gray+alpha, RGB and RGBA images with repeat and border wrapping. A shader samples both a gray+alpha texel and the colored border into an RGBA8 framebuffer. An undersized pixel unpack buffer forces a same-size reload to fail. The mesh must stop using the previous texture, restore unpack alignment and allow a fresh upload. The test supplies the destination handle pending #28.
* `mesh_materials` also checks that failed model reloads leave every affected mesh untextured before reporting the known material mapping issue (#32).
* These tests do not establish active mouse sensitivity, transparent blending, native-driver behavior, leak freedom or support for every image format. Lua tests cover packaged startup, persistent and isolated states, diagnostics, callback failures, invalid camera writes and shutdown. lua_gameplay checks extensions, transforms, lighting and rollback. The demo checks the World bridge and shader uniforms and requires clean GL startup.

## Frustum culling

CPU cases exercise cached local boxes against six clipping planes, including contact, offset geometry, rotation, negative and zero scales, camera turns and aspect changes. The GL case moves a two-part OBJ so either part or neither part can be seen. It checks framebuffer pixels and verifies that a fully rejected model leaves the model uniform untouched. The collision_render case now requires the current transform after separation.

## Fixed HUD

Use the top bar to switch panels or click the active button to hide it. Hold P to emit particles. Settings affect the current session. Fullscreen uses the primary monitor at its current video mode. Unchecking it or restoring defaults returns to the previous window placement. The fixed_hud test drives ImGui with simulated clicks, checks panel flags, resizing, retained particle values and GL state changes. Verify actual VSync pacing on a desktop where the driver honors the swap interval.

The lua_hud case simulates toolbar clicks, start, pause, one update, failed reload,
resume, successful reload and stop. A failed reload must preserve script state and
keep the error visible across subsequent frames.

photo_mode drives the toolbar, F10 and Escape with the HUD hidden, verifies camera isolation, frozen game time,
Lua, collisions and particle state, then checks the first live simulation tick.

## Window and input

input_edges, input_routing and input_replay run without a window. They cover taps,
held state, multiple bindings, capture, focus, motion, connection events and replay at
30 and 120 Hz. input_callbacks checks callback ownership, single delivery of text and scroll, UI capture, detach and reattach, F5, mode transitions and
window metrics. The scene case verifies Lua action queries. On a desktop, check
focus changes with RMB held, minimize/restore, cursor recapture and moving between
monitors with different scale factors. CI uses a virtual display.
