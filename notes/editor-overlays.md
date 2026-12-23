# Editor overlays

The editor draws its own things in the viewport (grid, outlines, gizmos, icons, labels) as **overlays**: drawn every
frame from editor state, never stored in the scene.

## Why not entities

An "editor only" flag on entities (Unity's hideFlags) means every system has to filter them: serialization, the
play-mode copy, the hierarchy panel, scripting, export, `CollectAssets`. Miss one filter and a gizmo ships in a game.
Overlays have no scene behaviour, so they don't need to be entities.

## Rules

- **Immediate mode.** Rebuilt every frame from `EditorContext` (selection, tool, camera). Nothing to save, copy into
  play mode or strip from an export.
- **Overlays read the scene, never write it.** Changing the scene is a tool's job (through the same paths as the
  inspector), not a drawing's.
- **Engine owns primitives, editor owns content.** `Engine/` gets generic drawing (quads, text, lines, billboards). What
  to draw and when lives in `Editor/src/Overlays/`. Nothing editor-specific goes into the engine.
- **`SceneRenderer` draws the scene only.** It takes no editor input, so the editor and the Runtime render a scene
  identically.

## The frame

Er is een interface `ViewportOverlay` die DrawWorld en DrawScreen kan implementeren.

```
ViewportPanel::OnUpdate
  framebuffer bind, clear, id attachment = -1
  1. SceneRenderer::DrawWorld     meshes, world-space canvases
  2. overlay->DrawWorld  (each)   grid, selection outline, later: icons, frustums, bounds
  3. SceneRenderer::DrawScreen    screen-space canvases (the game's HUD)
  4. overlay->DrawScreen (each)   inside one R2D::BeginScene(target_size) batch
  framebuffer unbind
ImGui / ImGuizmo                  panel UI and manipulation handles, on top of the image
```

- World overlays go before the HUD so an outline never covers the game's UI; screen overlays go after, because they're
  editor UI.
- In the world pass, depth testing is on: the world hides what's behind it. The grid writes the depth of the floor it
  hits, so it's drawn after the meshes, not before.
- Order within a pass = order in `ViewportPanel::overlays_`.

## API

`Editor/src/Overlays/ViewportOverlay.h`:

```cpp
struct OverlayContext {
	EditorContext& editor;
	Scene* scene;          // the play copy while playing; null with no project
	const CameraView& view;
	glm::vec2 target_size;
	bool playing;
};

class ViewportOverlay {
public:
	virtual void DrawWorld(const OverlayContext&) {}   // through the viewport camera, depth tested
	virtual void DrawScreen(const OverlayContext&) {}  // R2D, pixels, (0,0) bottom-left
};
```

- One class can draw in both passes (a rect tool: an outline in the world, a size label on screen).
- The viewport owns the overlays. Later: a tool owns its overlay and the viewport asks the active tool for it; a View
  menu toggles the always-on ones (grid, icons, canvas bounds), saved in `Preferences`.
- Several viewports each own their list; nothing in an overlay may be global.

## Engine primitives

| Primitive                                                                                                                    | Space         | State   | For                                                                                              |
|------------------------------------------------------------------------------------------------------------------------------|---------------|---------|--------------------------------------------------------------------------------------------------|
| `R2D` quads + text                                                                                                           | screen, world | exists  | labels, rect fills, handles                                                                      |
| `GridDrawer`                                                                                                                 | world         | exists  | ground grid                                                                                      |
| `WorldRenderer::DrawOutline`                                                                                                 | world         | exists  | selection                                                                                        |
| Line renderer: `Lines::BeginScene(view)`, `DrawLine`, `DrawRect(transform)`, `DrawBox(aabb, transform)`, `DrawFrustum(view)` | world, screen | **new** | canvas rects, bounds, camera frustums, light ranges                                              |
| Billboard: `R2D::DrawBillboard(position, size, texture, view)` (quad facing the camera, constant pixel size optional)        | world         | **new** | light and camera icons                                                                           |
| `Command::SetDepthWrite(bool)` + R2D `BeginScene(view, DepthMode)`                                                           | -             | **new** | overlays that are hidden by the world but don't hide it (icons), and depth-tested world canvases |

The line renderer is batched like R2D (one `GL_LINES` buffer per pass). Games can use it too, for debug drawing.

## Picking

The viewport framebuffer has an entity-id attachment (R32I, cleared to -1) that both colour draw buffers write to. **Any
shader drawing into it must write an id, or that attachment is undefined** where it draws. Today: Phong writes the
entity, the grid writes -1, **R2D writes nothing**, so text and boxes currently leave undefined ids.

Rules:

- Scene geometry writes its entity id. R2D gets a per-vertex `a_PickId`, which makes 2D entities clickable in the
  viewport too.
- Overlays write **-1** by default (the viewport can't select them).
- Clickable gizmos write a reserved range: **id <= -2** is a gizmo handle (`-2 - handle`). `ReadHoveredEntity` then
  splits: `>= 0` entity, `-1` nothing, `<= -2` handle.
- Alternative: a per-attachment write mask (`glColorMaski`) so overlays leave the id untouched. That's simpler, but it
  rules out clickable handles.

Known gap after step 1: the grid is now drawn after the meshes, and still writes -1 where its lines are. A mesh
**below** the floor can't be picked through a grid line. Fixed by the mask or by the id rules above.

## Shared 2D layout

`CanvasLayout::LayoutScreenSpaceCanvases(scene, target_size)` returns every 2D element as `{entity, rect, transform}`,
in draw order (see `notes/ui-plan.md`):

- `SceneRenderer` turns the elements into quads.
- A canvas-bounds overlay uses it to outline each rect (and its anchors) with the line renderer.
- `HitTest` finds the element under the mouse with `inverse(transform)`.

The screen-space scaling (the reference size always fits the target) then exists once, so the editor and the renderer can't
disagree about where a box is.

## ImGui draw list or engine primitives

| Need                                                             | Use                                                            |
|------------------------------------------------------------------|----------------------------------------------------------------|
| Screen-space labels, handles, rubber-band selection in the panel | `ImGui::GetWindowDrawList()`: no engine work, input comes free |
| Anything in the 3D world that should be hidden by geometry       | engine primitives, world pass                                  |
| Anything that has to appear in captures or thumbnails            | engine primitives (the draw list isn't in the framebuffer)     |
| Translate / rotate / scale                                       | ImGuizmo, as now                                               |

## Roadmap

1. **Done:** overlay pass (`ViewportOverlay`, `OverlayContext`); grid, selection outline and debug text moved into
   `Overlays/BuiltinOverlays`; `SceneRenderer` split into `DrawWorld` / `DrawScreen`, `outlined` removed.
2. Id rules: `a_PickId` in R2D, overlays write -1, the grid gap closed. 2D entities become clickable.
3. `Command::SetDepthWrite`, R2D depth mode (fixes world-space canvases drawing over the 3D scene too).
4. Line renderer + `CanvasLayout`; canvas-bounds overlay for the selected 2D entity.
5. Billboard icons for lights and cameras; frustum overlay for the selected camera.
6. View menu with overlay toggles, saved in `Preferences`.
7. Tools own overlays; first one: a rect tool for 2D (drag edges, anchors).

## Open questions

- Should `GridDrawer` move to `Editor/`? Only the editor uses it, but it's a generic primitive.
- Clickable gizmos (reserved ids) or ImGuizmo-style handles through the ImGui draw list for 2D?
- Expose the line renderer to Lua for game debug drawing?
