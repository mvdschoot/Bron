# Renderer plan: clean drawers under a simple scene renderer

## The idea in short
Drawing a scene is two jobs. One is deciding *what* to draw: walking the entities and finding the meshes, lights and canvases. The other is *how* to draw it: shaders, buffers, render state, draw calls. Today `WorldRenderer` does both for meshes, and `Renderer2D` mixes the drawing with a "current entity id" that the canvas code sets before each draw.

This plan separates the two jobs **without adding a frame layer in between**. There are three layers, from the top:

1. **Scene renderer**: renders the scene. It walks the scene, turns what it finds into primitives and hands them to the drawers **in a fixed order**. That order is written as code, one call after another, and it is the whole of the pass structure. Its helpers, `CanvasLayout` and `TextLayout`, do the turning into primitives for canvases and text.
2. **Drawer layer**: `MeshDrawer`, `QuadBatcher` and `GridDrawer`, with `LineBatcher` to come. Each one takes plain structs (primitives) and knows nothing about scenes.
3. **Device layer**: `Command`/`API` over OpenGL, and a `RenderTarget` to draw into. Vulkan would replace this layer later.

There's no render list, no draw items and no `FrameRenderer`. The engine is small, and nearly everything a list would give can be done more simply (see "Why no render list yet"). The drawers take primitives, so a list can be added later without changing them.

## The layers

**Scene renderer** (knows the scene)
- **SceneRenderer** renders the scene. Each mesh entity becomes a `MeshPrimitive` and each point light a `PointLightPrimitive`, both for `MeshDrawer`. SceneRenderer resolves asset handles, including the magenta material for a missing one, so no drawer ever touches the asset manager.
- Its helpers turn something bigger into primitives. They own no GPU state, so they aren't drawers:
  - **CanvasLayout** lays out one canvas (anchors, nesting) and turns its boxes and text into `QuadPrimitive`s, which SceneRenderer submits to `QuadBatcher`. SceneRenderer decides which canvases, in what order, and where each one goes (its world placement, or the scaling to the screen); CanvasLayout only reads the subtree under the canvas it is given. The layouts never submit anything themselves. Only SceneRenderer calls it, so it isn't in `Bron.h`.
  - **TextLayout** turns a string and a font into one `QuadPrimitive` per glyph, and gives the text's size, which CanvasLayout needs to align text (see "Helpers").
- **Editor overlays** keep their current `DrawWorld`/`DrawScreen` hooks and call the same drawers directly, using the same helpers (`draw::Text`, the line shapes).

**Drawer layer** (knows how to draw one kind of primitive)

A drawer owns GPU state: a shader, a vertex layout, buffers, and the render state it sets. So the drawers split by shader and vertex format, not by 2D and 3D.

- **MeshDrawer**: meshes, point lights and outlines. It collects meshes and lights between `Begin` and `End`, uploads the lights and sorts the meshes there, so the sort stays inside the drawer.
- **QuadBatcher**: quads. Vertex buffer, texture slots, flush. It draws in the order it is given.
- **GridDrawer**: the editor grid.
- **LineBatcher** (new, step 5): lines, built as thin quads on the GPU. It is a drawer, not a helper on top of `QuadBatcher`: a line's corners are pushed out in screen space by its own vertex shader, so it needs its own vertex layout and shader (see "The line renderer").

**Device layer**
- **Command / API**: unchanged.
- **RenderTarget** (new): the framebuffer a viewport draws into, with a fixed attachment layout (see below).

## The primitives
These are plain structs: no pointers into the scene, nothing a drawer has to ask the scene about. Every primitive that can be clicked carries an `entity_id`, where -1 means "nothing to pick". Pointers are raw and don't own anything: the asset manager's cache keeps meshes, materials, textures and fonts alive for the whole frame.

```cpp
struct MeshPrimitive {
    const assets::MeshAsset* mesh;
    const MaterialBase* material;   // never null: the magenta material stands in for a missing one
    glm::mat4 transform;
    i32 entity_id = -1;
};

struct OutlinePrimitive {
    const assets::MeshAsset* mesh;
    glm::mat4 transform;
    glm::vec3 color;
    float width;                    // world units
    i32 entity_id = -1;             // the wrapped entity, so clicking the ring selects it
};

struct QuadPrimitive {
    glm::mat4 transform;            // places the unit square (0,0)-(1,1)
    glm::vec4 color;                // tint when textured
    const Texture* texture = nullptr;   // null = white
    glm::vec4 uv_rect{0, 0, 1, 1};      // x, y, width, height
    i32 entity_id = -1;
};

struct LinePrimitive {
    glm::vec3 a, b;
    glm::vec4 color;
    float thickness_px = 1.0f;
    i32 entity_id = -1;
};

struct PointLightPrimitive { glm::vec3 position; glm::vec3 color; };
```

There's no base class and no `TextPrimitive`: by the time text reaches a drawer it is quads.

## The drawers' shape
Every batching drawer follows the same pattern: `Begin` sets the view and the render state it needs, `Submit` takes one primitive, `End` draws what's left.

```cpp
class MeshDrawer {
public:
    static void Begin(const CameraView& view);
    static void Submit(const MeshPrimitive& mesh);
    static void Submit(const PointLightPrimitive& light);
    static void End();   // uploads the lights; sorts by material, then mesh; binds each material once
    static void DrawOutlines(const CameraView& view, std::span<const OutlinePrimitive> outlines);
};

enum class DepthMode : u8 { kOff, kTestOnly };

class QuadBatcher {
public:
    static void Begin(const CameraView& view, DepthMode depth);  // world space
    static void Begin(glm::vec2 target_size);                     // screen pixels, no depth
    static void Submit(const QuadPrimitive& quad);
    static void End();
};
```

- **The entity id travels with the primitive.** `MeshDrawer` sets `u_EntityId` per draw. Quads and lines carry it per vertex, because one batch holds many entities. There's no `SetEntityId` and no current-id state anywhere, so an id can't leak onto the next thing drawn.
- **Each drawer sets the state it needs in `Begin`** and puts back the resting state that `API.h` describes in `End`. A caller never sets the depth test or blending by hand.
- **Lights are submitted like meshes.** SceneRenderer submits them between `Begin` and `End`, and the drawer uploads the light UBO in `End`. That removes the last place the drawing code reaches into the scene.
- **Statistics** live per drawer (draw calls, batches, shader and material binds, uniform calls), and `StatisticsPanel` shows each block. They replace `WorldRenderer::Statistics`.
- The drawers stay static classes, as the renderer is today. Drawing is single-threaded and goes `Begin` → `End`, so one set of buffers is enough.

## A frame, start to end
The order of the calls is the pass structure:

```cpp
void SceneRenderer::DrawWorld(Scene& scene, const CameraView& view) {
    // Opaque: depth test and write, sorted by material inside MeshDrawer.
    MeshDrawer::Begin(view);
    for (each point light) MeshDrawer::Submit(ToPrimitive(light));
    for (each visible mesh entity) MeshDrawer::Submit(ToPrimitive(entity));
    MeshDrawer::End();

    // World canvases: depth tested so walls hide them, no depth write, blended.
    QuadBatcher::Begin(view, DepthMode::kTestOnly);
    for (each world canvas, back to front)
        for (const QuadPrimitive& quad : CanvasLayout::Layout(scene, canvas, size, placement))
            QuadBatcher::Submit(quad);
    QuadBatcher::End();
}

void SceneRenderer::DrawScreen(Scene& scene, glm::vec2 target_size) {
    QuadBatcher::Begin(target_size);
    for (each screen canvas, by sort_order)
        for (const QuadPrimitive& quad : CanvasLayout::Layout(scene, canvas, size, scaling))
            QuadBatcher::Submit(quad);
    QuadBatcher::End();
}
```

The editor viewport keeps its current shape:

```cpp
target_.Resize(panel_size);
target_.Bind();
target_.Clear();                                       // colour, depth, stencil, then ids to -1
SceneRenderer::DrawWorld(*scene, view_);
for (auto& overlay : overlays_) overlay->DrawWorld(ctx);    // grid, outline, lines
SceneRenderer::DrawScreen(*scene, target_size);
for (auto& overlay : overlays_) overlay->DrawScreen(ctx);   // labels, over the HUD
target_.Unbind();
```

The runtime does the same without overlays, or calls `SceneRenderer::Draw`, which runs both halves.

**Order in 2D is call order.** `QuadBatcher` only cuts batches, never reorders them, so whatever is submitted later lands on top. CanvasLayout walks each canvas parent first, earlier sibling first, and SceneRenderer sorts the screen canvases by `sort_order`.

**World canvases sort back to front by canvas.** SceneRenderer sorts the world canvases by the view depth of their centre, then lays out and submits each one whole, in tree order. That way a label can never end up under its own background. Two canvases that cross each other can still sort wrong, which is the usual limit of sorted transparency.

## Render targets
Today `ViewportPanel` creates its own framebuffer (colour, ids, depth-stencil), clears the id attachment to -1 after `glClear`, and reads ids from attachment 1. All of that is renderer knowledge, so it moves into the engine:

```cpp
class RenderTarget {
public:
    explicit RenderTarget(glm::uvec2 size);
    void Resize(glm::uvec2 size);          // ignores 0x0 (a minimised panel), keeps the last good size
    glm::uvec2 Size() const;
    void Bind();
    void Unbind();
    void Clear();                          // colour and depth-stencil, then the id attachment to -1
    u64 ColorTexture() const;              // for ImGui::Image
    i32 ReadEntityId(i32 x, i32 y) const;  // -1 for nothing, or outside the target
};
```

- **The renderer fixes the layout:** attachment 0 is colour (RGBA8), attachment 1 is the entity id (R32I), plus depth24-stencil8. Callers don't pick attachments, so they can't get one wrong.
- **Each viewport owns its own target.** There's no global framebuffer.

## Helpers
The convenience of `Renderer2D::DrawQuad`/`DrawText` stays, as free functions that build primitives and submit them to the open drawer. They own no GPU state and know nothing about scenes, and they live next to the drawers in `Renderer/Draw/`:

```cpp
draw::Quad(position, size, color);                 // QuadBatcher::Submit
draw::Text("FPS 60", font, position, size, color); // TextLayout, then QuadBatcher::Submit per glyph
lines::Box(aabb, transform, color);                // LineBatcher::Submit, 12 times
```

- **TextLayout** is the part under `draw::Text`: a string and a font in, one `QuadPrimitive` per glyph and the text's size out. It is kept apart from drawing because CanvasLayout has to measure text to align it without drawing it. Later it can cache a text's quads until the text changes.
- **The line shapes** (`lines::Line`, `Rect`, `Box`, `Frustum`) only build `LinePrimitive`s.

## The line renderer
This draws lines between points, with a colour and a thickness, in world or screen space. All the editor's outline helpers are built from it: canvas rectangles, bounds boxes, camera frustums.

**Every line is a thin quad, built on the GPU.** OpenGL's own lines can't reliably be thicker than 1 pixel.
- Each line becomes 4 corners. Every corner carries both endpoints, plus which side and which end it is.
- The vertex shader projects both endpoints to the screen and pushes the corners sideways by half the thickness. **Thickness is in pixels**, so a line looks equally thick near and far.
- The fragment shader knows each pixel's distance from the line's centre and fades the outermost pixel. That gives soft edges without MSAA.
- **One catch:** a line that passes behind the camera can't be projected, so the shader first cuts it at the near plane. Otherwise such lines streak across the view.
- **State:** depth tested, blended, and picked through the entity id.
- Shapes are helpers, not drawer features: `LineBatcher` only ever knows single lines.

## Why no render list yet
A render list (every primitive of the frame in one list, split into passes, sorted, then drawn) is what Godot, Unity and Unreal use. Today almost everything it would give can be done more simply:
- **Sorting meshes by material** happens inside `MeshDrawer::End`.
- **2D painter's order** is call order, and the batcher keeps it.
- **World canvases hidden behind walls** only need the depth test on when their quads are drawn after the opaque meshes.
- **Picking without leaked ids** comes from `entity_id` in the primitive.

The one thing it would give that this plan can't: **sorting different kinds together**. That means see-through meshes and world-canvas quads mixed back to front in one pass. Bron has no see-through meshes yet.

**Add a render list when:**
- see-through meshes arrive and have to sort against world canvases;
- a render thread arrives (the list is what gets handed over);
- overlays or game code need to submit into a pass in an order other than call order.

**The move is cheap.** Call sites already build primitives. A list collects those same primitives into vectors instead of passing them straight to `Submit`, and replays them into the drawers in pass order. The drawers don't change.

## Implementation steps
Each step ends with the same picture on screen unless it says otherwise. Use the statistics panel to compare.

0. **Finish the work in progress.**
   - `CanvasRenderer.cpp` still calls `Renderer2D::SetEntityId`, and `PushQuad` reads `render_data.entity_id`; neither exists, so the build is broken. Pass the id as a parameter to `DrawQuad`/`DrawText` for now.
   - Remove the unfinished `RenderList.h/.cpp` from the work in progress; it isn't part of this plan.
   - Keep `RenderingPrimitives.h`, filled in as above.
   - Commit.
1. **RenderTarget.** `ViewportPanel` swaps its `Framebuffer`, `FramebufferSpecification` and its clears for a `RenderTarget`, and `ReadHoveredEntity` calls `ReadEntityId`.
2. **QuadBatcher.**
   - Rename `Renderer2D` to `QuadBatcher`, with `Submit(const QuadPrimitive&)` and the `Begin` overloads above.
   - Move text layout into `TextLayout`, and move the old convenience overloads into `draw::`, both in `Renderer/Draw/`.
   - Rename `CanvasRenderer` to `CanvasLayout`; it builds `QuadPrimitive`s and measures text through `TextLayout`.
   - Check: 2D picking still works on boxes and glyphs.
3. **MeshDrawer.**
   - Move the drawing half of `WorldRenderer` into `MeshDrawer`. SceneRenderer builds `MeshPrimitive`s with the asset lookups and the magenta fallback.
   - Let the material keep its resolved `Ref<Shader>`, so the sort compares pointers instead of looking shaders up by name.
   - Submit lights as `PointLightPrimitive`s.
   - Outlines take `OutlinePrimitive`s, and the ring writes its entity id again.
   - Delete `WorldRenderer`.
   - Check: same draw call and bind counts as before.
4. **World canvases depth tested.** `QuadBatcher::Begin(view, DepthMode::kTestOnly)`, with canvases sorted back to front. This is the first step that changes the picture, on purpose: tags behind walls are now hidden.
5. **LineBatcher:**
   - `LinePrimitive` and the line shader (corner expansion, near-plane clipping, soft edges, colour and id out).
   - The helpers `lines::Line`, `Rect`, `Box`, `Frustum`, in `Renderer/Draw/`.
   - Check: equal width near and far, no streaks through the camera, correct ids.
6. **Overlays with lines:** a bounds box for the selected mesh, a frustum for the selected camera, rectangles for the selected canvas element. Update `notes/editor-overlays.md`.
7. **Later, each on its own:**
   - A render list, when one of the triggers above arrives.
   - Sprites and billboards as quad sources.
   - Frustum culling while walking the scene.
   - Instancing for runs of the same mesh and material, which `MeshDrawer`'s sort already puts next to each other.
   - Front-to-back order within a material, so the depth test discards hidden pixels before they're shaded.

## Open questions
- Does the outline stay a mesh-drawer job, or become a post effect on the id buffer (outline wherever the id changes)? The second would also work for 2D selections.
- Should hidden parts of lines show faded? That needs a second line draw with the depth test inverted.
- Should games be able to draw debug lines from Lua?
- Do thick boxes need joined corners right away, or are square ends enough?
