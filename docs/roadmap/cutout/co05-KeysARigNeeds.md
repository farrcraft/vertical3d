# CO5. Keys a Rig Needs

Milestone 5 of the [cut-out authoring roadmap](../CutOutAuthoring.md). The timeline keys what a
rig holds beyond its joints, and shows it all on one sheet.

- **Gated by**: how the editor's curves hold a value that is not a number, such as an attachment
  or a draw order.
- **Needs**: [CO1](../completed/co01-RigsInTheScene.md). Keying a mesh's deform also needs the
  editing of [CO3](../completed/co03-MeshesFromImages.md).
- **Leads to**: [CO7](co07-PlayingAsAGamePlays.md) and [CO8](co08-RigsOut.md).

## What exists

- **The editor keys numbers.** A curve drives one property of an item, and a 2D joint has seven of
  them. A figure's slots, attachments and draw order have none.
  [editor/Animation.md](../../editor/Animation.md) describes what is keyed.
- **The timeline shows one row for each selected item**, with a key for every frame it has keys
  on. Chosen keys move along it together. It has no row for a slot, or for one of an item's
  properties.
- **The graph editor** draws the curves of the selected items.
- **There is no onion skin.**
- **The engine's clips hold all of it**: the attachment shown, colours, deforms, sequences, the
  draw order, inheritance and events with their values, as
  [Animation.md](../../api/Animation.md#cut-out-rigs) describes. The glTF reader and writer carry
  them.

## What it needs

- **Keys for** the attachment a slot shows, a slot's colours, the draw order, a mesh's deform, a
  sequence's frame and what a joint inherits.
- **Events**, defined on a figure with their default values, and keyed with values of their own.
- **A deform keyed in the views**: the artist moves a mesh's points at a frame, and the key holds
  their offsets.
- **A dopesheet**: every key of a rig, on a row for each slot and joint, with keys moved, copied
  and scaled in time across rows.
- **Onion skin**: the figure drawn faintly at the frames around the current one, by frame or by
  key.
- **The keys an import leaves out** read in, and every new key exported.

## Decisions

- **How the editor's curves hold a value that is not a number.**
  [ADR-0105](../../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md) makes
  animation scalar curves on item properties.

## Done when

A figure swaps its hand, changes its draw order, takes a tint, bends a sleeve by a deform and
fires a footstep, all keyed in the views and moved on the dopesheet. The exported clip gives the
same parts in the engine at every frame. A clip with each kind of key reads in and writes out with
none lost.
