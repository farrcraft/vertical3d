// Builds a cut-out figure of a robin from a painted file of layers, poses and keys it, and then
// takes up what an artist changed in the painting. The script saves the project and exports the
// figure as glTF.
//
// It reads robin.psd and robin_repainted.psd from the folder robin beside this file, so copy that
// folder into the project first. The second is the first one after an artist worked on it. An
// artist would save over the one file, and the line below that names the second is not needed then.
//
// The canvas has 200 pixels a side and 50 make a unit, so the figure is 4 units across, with the
// middle of the canvas at its joint root.

type Pair = [number, number];

// Each layer gets a slot, at its place and in its order. Tags in the layers' names do the rest: the
// paper is left out, the wing is a mesh, and both eyes are in one slot, which shows the open one.
create.figure_from_psd({ file: 'robin/robin.psd', name: 'Robin', pixels: 50 });

/** Make a joint beneath another, and put slots on it. Their images stay where they are painted. */
function joint2d(name: string, parent: string, [x, y]: Pair, length: number, slots: string[]): void {
    create.joint_2d({ parent, translation: [x, y, 0] });
    edit.rename({ name });
    joint.length({ items: [name], length });
    for (const each of slots) {
        slot.move({ figure: 'Robin', slot: each, joint: name, keep_place: true });
    }
}
joint2d('Hips', 'root', [0, -0.9], 0.8, ['Trunk', 'Breast', 'Shade']);
joint2d('Rump', 'Hips', [-0.6, 0.5], 0.9, ['Tail']);
joint2d('Neck', 'Hips', [0.4, 1], 0.6, ['Skull', 'Beak', 'Eye']);
joint2d('Shoulder', 'Hips', [0, 0.7], 0.8, ['Wing']);
region.bind({ figure: 'Robin', slot: 'Wing', joints: ['Shoulder'] });

// the breast sits a little lower than it was painted
region.place({ figure: 'Robin', slot: 'Breast', translation: [0.28, 0.58] });

/** Turn the joints and key them. The first pose is the one the robin is painted in. */
function pose(frame: number, hips: number, neck: number, wing: number, rump: number): void {
    const turns = { Hips: hips, Neck: neck, Shoulder: wing, Rump: rump };
    for (const [name, turn] of Object.entries(turns)) {
        transform.place({ items: [name], rotation: [0, 0, turn] });
    }
    timeline.set({ items: Object.keys(turns), frame });
}
timeline.range({ start: 1, end: 25 });
pose(1, 0, 0, 0, 0);
pose(9, -12, -14, -35, 14);
pose(17, 4, 10, 8, -10);
pose(25, 0, 0, 0, 0);

// The painting changed. The poses, the keys, the joints and the breast stay as they are, and the
// tail is found again though its layer has another name. The berry is new, and gets a slot in front
// of the eye, on the neck.
image.path({ image: 'robin', file: 'robin/robin_repainted.psd' });
image.read_again({ image: 'robin' });

// The wing is longer than the outline it had, so it is traced again. It keeps its weights.
region.trace({ figure: 'Robin', slot: 'Wing' });

// The leaf is gone from the painting. The figure keeps its slot until it is taken out.
slot.remove({ figure: 'Robin', slot: 'Leaf' });
image.remove_part({ image: 'robin', part: 'Leaf' });

project.save();
project.export_scene({ file: 'robin.glb' });
