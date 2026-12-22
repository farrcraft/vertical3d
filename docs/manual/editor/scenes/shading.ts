// The scene for the manual's picture of the Shading workspace: a red cube with a gold cone standing
// on it, lit from above, with the red material's values shown.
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

material.create({ name: 'Red Paint' });
material.set({ material: 'Red Paint', input: 'base_color', color: [0.6, 0.05, 0.03] });
material.set({ material: 'Red Paint', input: 'specular_roughness', value: 0.2 });

create.poly.cone();
transform.place({ translation: [0, 6, 0], scale: [4, 4, 4] });
material.assign({ items: ['Cone'], material: 'Gold' });

// the cube is made last, so it is the item selected and its material the one shown
create.poly.cube();
transform.place({ translation: [0, 2, 0], scale: [4, 4, 4] });
material.assign({ items: ['Cube'], material: 'Red Paint' });
