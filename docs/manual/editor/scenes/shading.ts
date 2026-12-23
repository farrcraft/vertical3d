// The scene for the manual's picture of the Shading workspace: a chequered cube with a gold cone
// standing on it, lit from above, with the chequered material's values and its pattern shown.
//
// scripts/pictures.ts starts the editor with this file after --script.

workspace.open({ name: 'Shading' });

// a distant light shines along its own +z, so this one is turned over to shine down and back
create.light.distant({ translation: [6, 9, 8], rotation: [145, 30, 0] });
edit.set({ path: 'emission.intensity', value: 3 });

material.create({ name: 'Gold' });
material.set({ material: 'Gold', input: 'base_color', color: [0.9, 0.6, 0.2] });
material.set({ material: 'Gold', input: 'base_metalness', value: 1 });
material.set({ material: 'Gold', input: 'specular_roughness', value: 0.3 });

// the squares are placed by the UVs a cube is made with
material.create({ name: 'Tiles' });
material.set({ material: 'Tiles', input: 'specular_roughness', value: 0.2 });
material.add_node({ material: 'Tiles', definition: 'ND_checkerboard_color3', name: 'Squares' });
material.set({ material: 'Tiles', node: 'Squares', input: 'color1', color: [0.6, 0.05, 0.03] });
material.set({ material: 'Tiles', node: 'Squares', input: 'color2', color: [0.8, 0.75, 0.65] });
material.set({ material: 'Tiles', node: 'Squares', input: 'uvtiling', vector: [16, 12] });
material.link({ material: 'Tiles', from: 'Squares', input: 'base_color' });
// the nodes stand close together, so both show in the graph's area
material.move_node({ material: 'Tiles', terminal: 'surface', position: [0, 0] });
material.move_node({ material: 'Tiles', node: 'Squares', position: [-0.9, 0.55] });

create.poly.cone();
transform.place({ translation: [0, 6, 0], scale: [4, 4, 4] });
material.assign({ items: ['Cone'], material: 'Gold' });

// the cube is made last, so it is the item selected and its material the one shown
create.poly.cube();
transform.place({ translation: [0, 2, 0], scale: [4, 4, 4] });
material.assign({ items: ['Cube'], material: 'Tiles' });
