# Griddy

One-click source layouts for OBS Studio. Podcasts, eSports, and custom grids are applied in a couple of clicks.

## Features

- **Griddy dock** (Docks → Griddy):
  - **Compact, responsive layout:** the gallery and the layout details share the dock through a draggable divider (remembered), the details scroll when space is short, gallery tiles resize to fill each row, and the preview sits beside the slot pickers when there's room. When the dock is much wider than tall, the gallery moves to the left and the details to the right (each arrangement remembers its divider).
  - **Canvas:** a dropdown (sized to fit the canvas name) next to the search box switches between Main and extra canvases such as [Vertical Canvas](https://aitum.tv/products/vertical) (OBS 31.1+), each shown with its resolution. It only appears when an extra canvas exists. Only layouts matching the canvas orientation are listed.
  - **Status line:** under **Apply**, shows how many sources are selected in OBS (so you know what a click will do) and the result of the last apply.
  - **Gallery:** layouts are grouped (Podcast, eSports, Overlays, Portrait, Square, Ultrawide, Starting Soon / BRB) and searchable.
  - **One click:** select sources in OBS (top of the Sources list = slot 1), then click a layout.
  - **Pick & apply:** with nothing selected, choose a source for each numbered slot and press **Apply to "Scene"**.
  - **Live preview:** the selected layout is drawn with each slot's source name.
  - **Rotate** moves each source to the next slot. This is handy for swapping who's main.
  - **Lock** (aspect lock) and the **⇆ / ⇅ Mirror** toggles (flip left/right and/or top/bottom) sit next to the layout name; **Adjust** (collapsible) holds the **Gap**, **Margin**, **Horizontal** / **Vertical** (slide the layout through any space it leaves free, e.g. up or down around items already in the scene) and **Main size** sliders and **Safe zone**.
  - **Safe zone:** shade the area covered by TikTok, YouTube Shorts or Instagram Reels buttons and captions (approximate), and optionally **Keep inside** it.
- **Built-in presets:**
  - *Podcast / panels:* Side by Side, Three Across, Four Across, 2x2 Grid, 2x3 Panel, 3x3 Grid, Pyramid (1 + 2), Interview, Talk Show, Host + 2 Guests, Host + 4 Guests, Co-Hosts + Guest, Debate, 4x4 Grid, Five Across, 2 + 3 Rows (5), 3 + 2 Rows (5), Round Table (6)
  - *eSports / gaming:* Main + Stacked, Main + Side Column (3 and 4 cams), Main + Top Strip, Main + Bottom Strip, Main + Team Strip (5), Main + Flanking, Team vs Team (2v2 / 3v3 / 5v5), Tournament Bracket (8), Main + Corner Cams (4), Main + Minimap, Dual Game (Split Screen), Quad Game, Caster Desk, L-Shape (1 + 5, use **Mirror** for cams on the right), Versus
  - *Overlays:* Picture in Picture, PiP Top Right, PiP Top Left, PiP Bottom Left, Two Corner PiP, Three Corner PiP, Split + Center PiP, Screen + Facecam, Screen + Facecam + Chat, Screen + Cam Sidebar, Slides + Speaker, Reaction, Lower Third Cam
  - *Portrait canvas:* Vertical: Game + Cam, Game + 2 Cams, Game + 2 Cams Side by Side, Cropped Game + Cam, Three Stacked, Top / Bottom Split, 2x2 Grid, Cam + Game PiP, Game + Cam PiP, Cam + Game + Chat, Game + Three Cams, 3x3 Grid, Duet + PiP, Game + Floating Cam
  - *Square (any canvas):* 2x2 Grid, Main + Strip
  - *Ultrawide:* Three Panels, Game + Side Columns
  - *Starting Soon / BRB:* Starting Soon (logo + countdown), Be Right Back
- **Layout editor** (Tools → Griddy Layout Editor, or **Edit Layout…** in the dock):
  - Toolbar for the name, Grid/Free mode and orientation. **Layout** and **Slot** tabs on the right; clicking a slot opens its tab.
  - **Group:** the gallery section a layout is listed under. Pick one, type a new name, or press **New…** to move the layout into a new group. The button's arrow has **Rename group…**, which renames it for every layout in it (renaming to an existing group merges the two).
  - **Grid mode:** set column and row weights (e.g. `2, 1`). Click a cell to add a slot, or drag across cells to merge them into one slot.
  - **Free mode:** draw slots anywhere, drag to move them, and drag a corner to resize. Snaps to a 1/48 grid.
  - **Orientation:** Any, Landscape or Portrait. This decides which canvases the layout is listed for.
  - **Per-slot options:** fit mode (crop to fill, fit inside, stretch), locked aspect ratio, and slot order.
  - **More** menu: import/export layouts as JSON, delete a layout, add any built-in presets you don't have yet, or reset to the built-in presets.
- **Spectrum styles** (needs [Spectrum](https://github.com/voidscape-development/spectrum)): **Adjust → Style** gives each slot a look made of Spectrum filters when the layout is applied: **Rounded**, **Rounded + Border**, **Card** (rounded with a drop shadow) or **Neon** (border and glow). Sizes are scaled per source so every slot looks the same, a slot covering the whole canvas is left plain, and the style is saved with the layout. Some presets come with one (Side by Side, 2x2 Grid, Interview, Talk Show, Picture in Picture, Screen + Facecam, Versus, Team vs Team (2v2)). The filters are named `Griddy …` and are replaced on every apply; **None** removes them. Without Spectrum these options are hidden and sources are left alone.
  - **Colors**: pick the border and glow color; a second color turns them into a gradient. **↺** goes back to the style's own.
  - **Shape** (Layout Editor → Slot): **Circle** or **Oval** instead of the style's rounded rectangle, e.g. for a round facecam.
  - **Background**: a `Griddy Backdrop · <scene>` item under the scene, filling the canvas: a **Gradient** in the layout's colors (darkened), or the **Blurred main source** (slot 1's source, blurred).
  - **Motion**: **Float**, **Pulse**, **Drift** or **Sway** (Spectrum Motion) on each slot, slightly out of step.
- Applying a layout is **one-shot and undoable** (Ctrl+Z). It sets the item's position and bounding box, so the items stay normal OBS sources you can tweak afterwards. Existing crops are kept.
- In Studio Mode, layouts apply to the preview scene. On other canvases they apply to that canvas's active scene. The source pickers update on their own when sources are added, removed or renamed, or the target scene changes.
- Already have a saved `layouts.json`? Use **More → Add Missing Presets** in the editor to get the newest presets while keeping your own layouts.

### How aspect lock works

Slot 1 is the main slot. In grid mode, column weights set the widths, and a locked slot sets the height of its rows. The whole group is then shrunk if needed and centered on the canvas. For example, **Main + Stacked** gives a 16:9 game with two cams stacked beside it at the same total height. In free mode, a locked slot is fitted inside its rectangle.

Layouts are stored globally in `plugin_config/griddy/layouts.json`, in the OBS config folder.

## Building

Griddy is based on the [OBS plugin template](https://github.com/obsproject/obs-plugintemplate) and needs Qt 6 and the obs-frontend-api. See the template wiki for [build system requirements](https://github.com/obsproject/obs-plugintemplate/wiki/Build-System-Requirements).

```sh
cmake --preset ubuntu-x86_64   # or macos / windows-x64
cmake --build --preset ubuntu-x86_64
```

CI (GitHub Actions) builds and packages Windows, macOS and Ubuntu.
