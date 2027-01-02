# Mouse input: one system for hover, press, click and drag

Everything that takes the mouse is submitted each frame, in draw order, by whoever draws it. The topmost item under the
mouse gets the input, and its owner decides what that means. What is not submitted does not exist for the mouse.

This way the editor can make its own things clickable, such as a resize handle, without putting them in a scene.

## The idea

There are two values:

- **`hovered`**: the topmost item under the mouse, found again every frame. While something is pressed, it stays that
  item.
- **`pressed`**: the item that was hovered when a button went down, kept until that button is released.

Everything else follows from them:

- **Enter and leave:** `hovered` changed since the last frame. This never happens during a drag.
- **Press:** a button goes down on `hovered`.
- **Drag:** the mouse moves while `pressed` is set. Until the release nothing else can be hovered or pressed.
- **Click:** the button is released while the mouse is still on `pressed`. Sliding off a button first cancels the click.

`pressed` has to be remembered, because during a fast drag the mouse can slip off the item it grabbed. This is the only
place where that happens.

## Engine

```cpp
class MouseInteraction {
    void Begin(glm::vec2 mouse);
    void SubmitRect(MouseTarget& owner, u32 id, Box2D rect, glm::mat4 transform);   // only counts if the mouse is in it
    void SubmitHit(MouseTarget& owner, u32 id);   // for your own test: "the mouse is on this item"
    void End();                                   // updates hovered; reports enter, leave and drag

    bool Press(MouseCode button);     // true if there was an item to take it
    bool Release(MouseCode button);   // true if Press took this button
    void Cancel();                    // forgets hovered and pressed, and tells nobody

    bool IsHovered(const MouseTarget& owner, u32 id) const;
    bool IsPressed(const MouseTarget& owner, u32 id) const;
};

class MouseTarget {   // everything does nothing by default
    virtual void OnEnter(u32 id);
    virtual void OnLeave(u32 id);
    virtual void OnPress(u32 id, MouseCode button);
    virtual void OnDrag(u32 id, glm::vec2 offset);   // since the press, in pixels of the surface
    virtual void OnRelease(u32 id, bool clicked);
};
```

- **Submit in draw order**, as with `QuadBatcher`. An item the mouse is on replaces an earlier one, so there is no list
  to keep. An item the mouse is not on changes nothing.
- **Custom hit testing** is doing any test you like, and calling `SubmitHit` if the mouse is on the item.
- **`OnDrag`** gets the distance since the press, not since the last frame. Otherwise a corner that stops at a minimum
  size would no longer line up with the mouse when you drag back.
- **A second button** during a press is taken too, but no owner is told. `Release` returns what `Press` returned for
  that button, also after a `Cancel`, so the game never gets a release without its press.
- **`Cancel`** is for when the items no longer exist, such as when play mode stops.
- **`id`** is a plain number that only its owner understands, like `entity_id` in the drawing primitives.
- There is one `MouseInteraction` per surface: the viewport's image, or the game window. Layers that draw on the same
  surface share it.
- The engine does not know that overlays exist. A game with its own C++ layers can own items in the same way.

## From a scene to items

```cpp
void SubmitScreenSpaceCanvases(Scene& scene, glm::vec2 target_size, MouseTarget& owner, MouseInteraction& mouse,
                               const std::function<bool(const Scene&, entt::entity)>& filter);
```

This goes through the elements of `CanvasLayout` and submits those that `filter` lets through, with the entity as id. An
element submits its rect or, if all it draws is text or a `Line2DComponent`, one rect per line of text and the strip that
the line covers.

The filter is a predicate and not an enum, so the engine does not have to know what "editing" is:

- **While playing**, in the editor and the runtime alike, it is `IsClickable` from the engine: the element
  has an `on_press` script or blocks the mouse. Later rules, such as disabled buttons, go here.
- **While editing**, it is a function in the editor: the element draws something, so everything visible can be selected.

What a filter does exactly:

- It looks at one element at a time. The children of an element that is filtered out are still checked, because a button
  is often inside an empty element that cannot be clicked itself.
- An element that is filtered out is not there for the mouse. The click goes to whatever lies below it.
- It knows nothing about the mouse. `SubmitRect` checks that afterwards.
- It never sees hidden elements. `CanvasLayout` already skips those, with their children.

This solves two problems:

- **A label on a button.** The label is drawn on top, but it is not submitted, so the button's own rect gets the click.
  This also works for a button that is an empty element with an image and a label in it. The part of a label that sticks
  out of its button is not clickable.
- **Elements without a script that cover something.** A menu background has to stop clicks, or you shoot through the
  menu. A vignette or a crosshair has to let them through. Both can be a box without a script, so the engine cannot tell
  them apart. `Box2DComponent` therefore gets a `blocks_mouse` setting. It is off by default, because most boxes are
  decoration, and an icon in a button would otherwise take the button's clicks.

## Editor

Every frame before drawing, and again right before a `Press` or `Release`, `ViewportPanel` does this:

```cpp
mouse_.Begin(point);
SubmitScene(mouse_);                             // entity id buffer, then SubmitScreenSpaceCanvases
for (overlay : overlays_)
    overlay->SubmitItems(context, mouse_);       // the same rects that it draws
mouse_.End();
```

- **Again before a press or release**, because the mouse can have moved since the frame was drawn. This needs the
  current position from `Input::MousePosition()`, as ImGui only updates its own once per frame.
- **The viewport owns the scene's entities.** Its `OnPress` selects while editing, and calls `CallOnPress` while
  playing.
- **An overlay owns its own items**, and knows what they do. A new overlay needs no change in the viewport. Overlays
  get the `EditorContext` when they are created, like panels, and submit nothing while playing.
- **The entity id buffer** is only submitted while editing. While playing, a 3D object would keep every click on it from
  the game.
- **A press on nothing** clears the selection while editing, and goes to `on_event` while playing.
- **Outside the image, or where ImGui has something on top of it** (the gizmo, the Play button), nothing is submitted.
  A press there is not for the viewport at all, so it does not clear the selection either.
- Overlays may change the scene, but only when reacting to the mouse. Drawing and submitting only read. This replaces
  the rule in `editor-overlays.md` that they never do. The reserved ids (`<= -2`) for clickable handles in that file are
  no longer needed either.
- Something clickable that an overlay draws in the 3D world, such as a light icon, writes its entity's id to the id
  buffer. Submitted as a rect, it would lie on top of the scene's UI.

## How it fits the layers

- `LayerStack` still offers a press to the top layer first. `EditorLayer` passes it to the hovered panel, and the
  viewport passes it to `Press`. The result says whether the event was handled.
- Inside the viewport, the submit order decides what is on top.
- Keys don't change: the focused panel gets them, and shortcuts for the whole editor stay in `EditorLayer`.

## Runtime

`WorldLayer` has its own `MouseInteraction`, owns the scene's entities, and does the same as the viewport while playing.

## Done

- `CanvasLayout` calculates where 2D elements are, for drawing and hit testing alike. Nothing is stored.
- The engine side of this plan. Nothing in the editor or the runtime uses it yet.
  - `MouseInteraction` and `MouseTarget`.
  - `SubmitScreenSpaceCanvases` and `IsClickable`, which replace `HitTest`.
  - `blocks_mouse` on `Box2DComponent`. Scenes saved without it still load.
  - `HasOnPress(entity)` and `CallOnPress(entity)` in `LuaManager`. The second runs `on_press(self)` on an element's
    scripts.
  - `Input::MousePosition()`, relative to the window, (0, 0) being its top-left corner.
- Double-clicking a 2D entity in the hierarchy no longer reads a `TransformComponent` it does not have.

## Steps

What is left is in the editor and the runtime.

1. **Select in the editor.** The viewport gets a `MouseInteraction`, submits the scene and owns its entities.
2. **Show the selection.** An outline around the selected 2D element, drawn as an overlay with `LineBatcher`. It has to
   set `entity_id` to -1: left out, it is 0, which is a real entity.
3. **`on_press` while playing in the editor.**
   - The viewport filters with `IsClickable`, and its `OnPress` calls `CallOnPress`.
   - `blocks_mouse` gets a checkbox in the inspector.
   - The game gets neither the press nor the release of a button, so pressing it does not also fire a gun. Stopping play
     mode calls `Cancel`.
   - `EditorLayer` now sends a release only to the hovered panel. It has to go to the panel that got the press, or
     `pressed` is never cleared.
4. **`on_press` in the runtime.**
5. **Dragging**, with the first resize handle: `ViewportOverlay::SubmitItems`.
6. **Hover**, with the first thing that lights up.

## Checks

- Steps 1 and 2: nested, rotated and scaled elements, text with empty space around it, and a 2D element over a 3D
  object. Clicking the gizmo or the Play button leaves the selection alone.
- Steps 3 and 4, in play mode and in an exported game: a button with a label and an icon, a blocking background over
  another button, a box that does not block, and releasing outside the viewport.
- Step 5: a handle over a 2D element and over a 3D object, and a drag that leaves the viewport.

## Later, once this works

- `on_click`, `on_hover_enter` and `on_hover_exit` for scripts.
- Reading the entity id buffer without waiting for the GPU, if reading it every frame turns out to be slow. The design
  stays the same.
- 3D in a game: a ray from the camera finds the closest object or world-space canvas. If that can be clicked, it is
  submitted before the screen UI. The rest of the system stays the same.
- Editing tools, buttons, images and text wrapping. The earlier plan for these is in git, commit `6e3a6a1`.
