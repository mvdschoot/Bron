# UI system: one shared core, used by the viewport tools and the game UI

## Your question: isn't the basis the same?
Yes. My first version split them too hard. A resize handle and a game button both need the same four things:
1. A rectangle somewhere on screen.
2. A test for whether the mouse is in it.
3. Memory of what is hovered and what is being pressed.
4. Something to draw.

So that becomes **one core in the engine**. Only the two ends differ:
- **Where the rectangles come from.** A button is an entity you made and saved. A handle is calculated every frame from whatever is selected.
- **What a click or drag does.** A button calls your Lua script. A handle changes a `RectTransformComponent`.

Handles do not become entities, because then saving, play mode, the hierarchy and export would all have to filter them out (the rule in `notes/editor-overlays.md`). Inspector and menus stay in ImGui, which already does that job.

## How it ties together
```
Scene entities --> CanvasLayout --> elements (rect + transform, in draw order)
                                      |-> SceneRenderer -> QuadBatcher     draws them
                                      |-> UiSystem      -> Lua on_click    game UI
                                      '-> RectTool      -> edits the rect  editor
                       UiSystem and RectTool both use HitTest + Interaction
```

## The core: `Engine/src/Bron/UI/`

### 1. CanvasLayout: where is everything? (code done)
`CanvasLayout.cpp` used to calculate rects and make quads in one go. Those are now split:
```cpp
struct LayoutElement {
    entt::entity entity;
    Box2D rect;            // canvas pixels
    glm::mat4 transform;   // canvas pixels -> target pixels
};
std::vector<LayoutElement> CanvasLayout::LayoutScreenSpaceCanvases(Scene&, glm::vec2 target_size);
```
- `CanvasLayout` keeps only the rects. Turning elements into quads is `ToQuads`, a local function in `SceneRenderer.cpp`. It is not a drawer: drawers own GPU state, and this has none.
- Nobody stores the rects. Drawing and hit testing each calculate them, so they cannot go stale, and two viewports of different sizes both get the right answer.
- The list is in draw order: canvases by `sort_order`, parents before children. The last hit is therefore the one on top.
- The canvas sorting and the `min` scaling from `SceneRenderer::DrawScreen` moved here, so drawing and clicking cannot disagree.
- Screen-space canvases first. World-space ones are drawn through `LayoutSingleCanvas`, which shares the same tree walk, but testing them needs a ray from the camera, so that comes later. `RectTool` will also need the parent's rect and transform; add those then.

### 2. HitTest: what is under the mouse? (code done, nothing calls it yet)
A free function in `Engine/src/Bron/UI/HitTest.h`, since it has no state.
```cpp
entt::entity HitTest(Scene&, glm::vec2 target_size, glm::vec2 mouse);   // target pixels, origin bottom-left
```
- Walks the elements backwards and returns the first hit, or `entt::null`.
- Rotated boxes are hard to test, so we do the reverse: move the *mouse* into the element's own space, where its rect is straight again. Then it is a simple min/max check. A zero scale has no inverse and counts as "no hit".
- What counts as a hit depends on what the element is:
  - **Box, image, button:** the whole rect.
  - **Only text:** the text's line boxes, not the rect. Empty space in a large text box is not a hit, and text that runs outside its rect still is.
  - **Empty container:** never.
- `TextLayout::Build(text, font, font_size, rect)` gives the glyphs and one box per line, and no quads; `ToQuads` makes those. A line box is as wide as the line, one `font_size` tall. Not per letter, or the mouse would fall through the gaps between letters.
- No per-pixel test. If an image with a transparent shape ever needs it, look up the alpha of its texture at the hit point, as an option on `ImageComponent`.
- 3D meshes keep the existing entity-id picking, used when `HitTest` finds nothing. It does not work for the game: the Runtime draws straight to the window and has no id buffer.

### 3. Interaction: hover, press, drag, click
A small state machine that knows nothing about entities or handles, only ids:
```cpp
struct Item { u64 id; Box2D rect; glm::mat4 to_clip; };
class Interaction { Move(items, mouse); Press(items, mouse); Release(items, mouse); Cancel(); };
```
- **Hover:** the topmost item under the mouse.
- **Capture:** after a press, that item owns the mouse until release. Without this, a fast drag loses the handle.
- **Click:** press and release on the same item. Sliding off first cancels it.
- **Drag:** starts after 4 pixels, so a shaky click does not move anything.

## Part A: editing in the viewport

### 4. Mouse input in `ViewportPanel`
- Add `Input::MousePosition()`, and one function from window coordinates to target pixels (origin bottom-left).
- **Done:** `viewport_position_` was only updated on resize, so picking was wrong after the panel moved. It now updates every frame.
- A click asks `HitTest` first, then falls back to the entity-id buffer for 3D.
- `EditorLayer::OnEvent` sends the mouse to the hovered panel only. Add a capturing panel to `EditorContext`, so a drag continues outside the viewport.
- Let ImGui move windows by their title bar only; otherwise dragging text in a floating viewport drags the window.

### 5. ViewportTool: how any component gets viewport UI
```cpp
class ViewportTool {                                  // Editor/src/Tools/
    virtual void Items(ctx, std::vector<Item>&);      // what can be grabbed
    virtual void OnDragStart / OnDrag / OnDragEnd / OnDragCancel(ctx, id, mouse);
    virtual void Draw(ctx, const Interaction&);
};
```
- `ComponentMeta` gets an optional function that creates a tool. The viewport runs the tools of the selected entity's components.
- Example for later: a camera tool adds one handle that changes `fov_y`. It needs one class and one registration, with nothing new in the viewport.
- Tools are off while playing. Overlays stay read-only.

### 6. RectTool: move and resize text, boxes and images
It is registered on `RectTransformComponent`, so everything 2D gets it.
- **Items:** the element's body, 4 edges and 4 corners. Handles are placed in screen pixels, so they stay the same size at any zoom.
- **Drawing:** outline with `LineBatcher`, then handles with `QuadBatcher`. They run after each other, since each resets the blend and depth state when it ends.
- **Move:** convert the start and current mouse to the parent's space, and add the difference to `offset_min` and `offset_max`. Anchors stay the same.
- **Resize:** turn that difference to the element's own axes and move only the grabbed edges. A rotated rect turns around its pivot, which shifts when the size changes, so I then correct the offsets to keep the opposite corner still. Minimum size is 1 pixel.
- **Cancel:** Escape restores the offsets saved at drag start.
- **Who gets a click:** ImGuizmo, handles, the selected body (its whole rect, also for text), other 2D elements, then 3D. Clicking the selected body without dragging selects what is on top there, so children stay reachable.

### 7. Text that fits its box
- `TextLayout` gets `Break` (split into lines at spaces for a maximum width) and `Measure` (size of the result). The line boxes from step 2 follow the same wrapping and alignment.
- `Text2DComponent` gets `wrap`, `align_x` and `align_y`. Old files lack these fields and the current JSON macro throws on that, so I switch it to the version with defaults.
- Defaults keep old scenes looking the same (no wrap, top left). New text gets wrap on and a wider starting box.

**Stop here for your review.** You can then drag, resize and align text and boxes.

## Part B: UI that works in the game

### 8. Components
- `ImageComponent`: texture handle, tint, `blocks_mouse`.
- `ButtonComponent`: `enabled`, plus a tint for normal, hovered, pressed and disabled. It tints the box or image on the same entity.
- `Box2DComponent` also gets `blocks_mouse`.
- Each new one needs: `AllComponents`, save and load in `Serialization.cpp`, an inspector, and a create menu entry. The image also goes in `CollectAssets`, or exported games miss the texture.

### 9. UiSystem: the core connected to a running scene
- Owned by `Scene` and created in `OnRuntimeStart`. The editor's play mode and `WorldLayer` both tell it the camera, target size and position on every frame.
- It feeds the result of `HitTest` to `Interaction`. If the hit element is not a button, it looks up through its parents, so clicking a label presses the button under it.
- Hover and press state goes in a temporary component that is never saved. The quad function in `SceneRenderer.cpp` reads it to pick the tint.

### 10. Input order and Lua
Example, a click on a "Start" button:
1. `Scene::OnEvent` gives the press to `UiSystem` first. The button captures it, and scripts do not see it, so the player does not also shoot.
2. The button is drawn with its pressed tint.
3. On release over the button, `LuaManager` calls `on_click(self)` on the scripts attached to that entity.

- Scripts also get `on_hover_enter`, `on_hover_exit` and `on_press`. They are called when something changes, not every frame.
- Polling the mouse from Lua is also blocked while the UI has the mouse.
- Lua gets access to text, box, image, button and rect, so a script can write `self.entity.text.text = "Score: 10"`.

## Order of work and checks
- Steps 1 to 10 in order, building after each. Step 1 must not change the picture.
- After step 2, first make 2D elements selectable by clicking and outline the selection. That shows whether the layout and hit test are right before anything builds on them.
- By hand in the editor: nested, rotated, scaled, stretched and world-space elements; dragging out of the panel; an old scene file.
- For Part B: play mode, then an exported game with an image and a button.
- Small fix on the way: double-clicking a 2D entity in the hierarchy reads a `TransformComponent` it does not have.
- I update `notes/editor-overlays.md` to match.

## Not included
Undo (the editor has none yet; drag start and end are the places to hook it in), snapping, dragging anchors, automatic lists and grids, text input fields, gamepad navigation, screen stack.

## Questions for you
- When you resize text, should it re-wrap at the same font size (my pick) or scale the font?
- The project has no tests. The core is pure maths and easy to test: do you want a small test program for it, or only checks by hand (my assumption)?
