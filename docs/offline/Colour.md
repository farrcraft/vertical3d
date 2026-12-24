# Colour management

This page is for anyone changing how moya names colours, converts between colour spaces and
shows a picture on a display. The conversions are the api library `colour`'s, which goes through
OpenColorIO. [api/Colour.md](../api/Colour.md) describes its configuration, how a space is named
and each conversion. This page says how moya uses them.

moya renders with `v3d::colour::Config`'s built-in ACES 2.0 CG configuration unless its caller
gives another.

Background: [ADR-0198](../adr/offline/0198-offline-the-working-space-is-opencolorios-scene-linear-role.md)

## ACEScg inside, the working space outside

The film holds the beauty in ACEScg, and the RGB-to-spectrum table takes ACEScg, whatever the
working space.

- **A scene's colours convert into ACEScg** by `input(space)`, before their spectrum is found. An
  untagged colour is read in the working space.
- **A colour in a space the configuration lacks is read in the working space.** A material's
  colours, colour primvars and lights convert through `colour::Inputs`, which notes why, once for
  each such space. A render logs the notes and goes on. A light's texture in such a space is read
  in the working space too, and reported.
- **An output written in the working space** goes through `output()`, and names the working
  space's ID in its header.
- **An 8-bit picture and the editor's render view** go through `display(display, view)`. A
  session's `show()` returns why a view cannot be shown and keeps the pictures as they were, and a
  PNG output's write returns it.
- **A snapshot's beauty** is the first three floats of each pixel, so a transform converts it in
  place with the snapshot's stride.

## The table of ACEScg

`moya/libmoya/colour/` holds `RgbTables.h` alone. Its `v3d::moya::colour::acescgTable()` is the
RGB-to-spectrum table fitted for ACEScg when moya is built, which [Spectra.md](Spectra.md)
describes. It is moya's because kernel code reads it.
