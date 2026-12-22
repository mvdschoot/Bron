# Bron architecture notes

## Road to a game
Needed, roughly in order:
1. **Runtime target** (`BronRuntime`): same `Bron` lib, own `CreateApplication()`, no editor/ImGui panels.
2. **Play mode**: copy the scene on Play, simulate the copy, throw it away on Stop.
3. **`CameraComponent`**: the camera is an entity in the scene. Remove `Scene::camera`; pass the camera to `SceneRenderer::Draw(scene, camera)`.
4. **Gameplay code**: Lua scripts (data, export stays a copy) or a C++ game target (export must compile).
5. **Physics in the ECS**: `RigidBody`/`Collider` components; `Physics/System` is disconnected from entt today.
6. Later: input actions, audio (miniaudio), multiple scenes, asset UUIDs + prefabs, UI, save games.

## Export
Export copies, it doesn't compile: **prebuilt runtime exe + project data + a rule for finding the data.**
1. Folder: copy runtime exe + DLLs, collect referenced assets, write `game.brn`.
2. Pak: all assets in one file behind an `AssetSource` interface (loose files in editor, pak in runtime).
3. Single exe: append the pak to the exe with a footer (Godot-style).

## Runtime startup / `game.brn`
- Manifest lives next to the exe (not `../`), found with `Platform::ExecutableDirectory()`; allow `argv[1]` override for dev.
- Runtime calls `paths::SetRoots(exe_dir, exe_dir / assetDirectory)`, the same idea as `Project::MakeActive()`.
- **Contains app config only**: name, startup scene, window settings, input bindings, flags.
- **Not layers** (they're code) and **not cameras** (they live in scenes).
- Export *derives* it from the project `.brn`: strip editor-only fields, rewrite paths, validate (scene exists, primary camera).

## Layers
- A layer is a **mode, not a widget**. It orders who gets the frame and the input.
- One `LayerStack`: `[ layers | overlays ]`. Update/render front→back (overlays draw on top); events back→front (overlays get input first, `is_handled` stops propagation).
- The stack doesn't own layers. `Run()` calls `DetachAll()` while the GL context is still alive.
- Default empty `Layer` methods; override only what you need.
- **TODO**: deferred push/pop queue. Pushing/popping from inside `OnUpdate`/`OnEvent` invalidates the iterator.
- Editor panels are not layers; `EditorLayer` owns them.

## Scenes
- A scene is **data (a document)**. It is never a member of a layer.
- Owned by `Project` (editor) or a `SceneManager` (runtime); layers get a `Scene*`.
- Multiple live scenes: play-mode copy, async transitions, thumbnails, streaming.

## Screens & UI
- **A screen is not a layer.** Runtime has ~3 layers: `WorldLayer`, `UiLayer`, `DebugOverlay`.
- `UiLayer` hosts a data-driven **screen stack** (`Push`/`Replace`/`Pop`; per screen `opaque`, `blocks_input`). 100 screens = 100 files, no new C++.
- **A screen is a `Scene`**. Add `RectTransform`, `Image`, `Text`, `Button` components and reuse serialization + editor panels.
- Pause menu = `ui.Push("UI/Pause.scn")` with `opaque = false`; the game layer stops simulating but still renders.
- Button actions as data: `navigate:…`, `pop`, `quit`; real logic needs `script:…` (Lua).
- A retained UI system is a big project. Size it for game UI; for tool-style UI, ImGui is fine.

## Canvas & component rules
- Don't restrict components per scene. Systems query only what they understand (`view<Transform, Mesh>` never sees text).
- `CanvasComponent { Screen | World }`: a UI element renders relative to its nearest canvas ancestor.
  - World canvas: name tags, damage numbers (depth-tested).
  - Screen canvas: HUD, allowed inside a level scene too.
- A layer renders all passes of the scenes it owns: meshes → world canvases → screen canvases.
- Constrain **relationships**, not locations: `RectTransform` needs a canvas ancestor; `Button` requires `RectTransform`. Add `requires` + validation to `ComponentMeta` and run it at export too.
