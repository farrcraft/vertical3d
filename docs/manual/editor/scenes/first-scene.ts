// The tutorial's scene for the manual's picture of the editor: a cube and a cone, each where its
// Create menu item puts it, at the centre of the grid.
//
// scripts/pictures.ts starts the editor with this file after --script.

workspace.open({ name: 'Modelling' });

create.poly.cube();
create.poly.cone();
