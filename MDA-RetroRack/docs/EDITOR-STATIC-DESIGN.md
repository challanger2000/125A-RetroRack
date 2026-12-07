# MDA RetroRack · editor layout

Logical canvas 920 × 600, fixed aspect ratio. The host editor scales one live
component tree continuously from 60% to 150% with a bottom-right resize handle.
The saved project restores size. Loading a rack preset keeps the editor size.

| Logical bounds | Group |
| --- | --- |
| 0,0 to 920,82 | Carbon header. Authoritative 125A master logo at left, product name and Rack load/save. Master Mix and Host Bypass at the right edge. |
| 14,90 to 906,570 | Scrolling rack. Each row has a raised charcoal panel, title, Move Up/Down, Bypass, Remove and original named controls below. Add Effect follows the last row. |
| 14,574 to 898,595 | Rack or DSP status when actionable. |
| 898,578 to 920,600 | Editor resize corner. |

Use the official master vector from the VST3 bundle resource directory from 125A-Branding HEAD
`20c4d9d2a3b37e6a8d17e693ed76d9351203c288` without changes to its geometry.
The panel uses drawn Carbon weave and separate dark module rows. Keep original
MDA control labels and parameter order. Frequency bands from SpecMeter are
read-only. Use an intentional normalized presentation where an original
physical mapping has not yet been verified.

## Consistent controls (owner visual feedback, 2026-12-07)

Header action buttons: 104 x 34 logical px, 6 px gaps; row actions: 80 x 28, 6 px gaps. Bypass uses the same rectangular button with a latched colour rather than a different checkbox shape. All editable values: 64 x 18 logical px, identical dark fill, outline and text styling. Master/trim captions and control widths align. The full-width Add Effect action and module panels are intentional structural exceptions. GUI regression inspects the actual child bounds for each of the 35 effects; rerender both PNGs for owner review.
