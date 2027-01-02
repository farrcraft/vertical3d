// Builds an arm whose painted sleeve is traced into a mesh, bends it at the elbow over a second,
// and gives it a second skin with a plum sleeve that bends the same way. The script saves the
// project and exports the figure as glTF.
//
// It reads three images from the folder lamplighter beside this file, so copy that folder into the
// project first.
//
// The arm rests straight out along +x, the way the sleeve is painted. Its elbow is 0.6 units along.

type Pair = [number, number];

/** Where the elbow is along the arm. */
const ELBOW = 0.6;

/** Make a joint beneath another, with a bone this long. It rests at a place in the parent. */
function joint2d(name: string, parent: string, [x, y]: Pair, length: number): void {
    create.joint_2d({ parent, translation: [x, y, 0] });
    edit.rename({ name });
    joint.length({ items: [name], length });
}
create.figure({ name: 'Arm' });
joint2d('Upper', 'root', [0, 0], ELBOW);
joint2d('Forearm', 'Upper', [ELBOW, 0], 0.55);

// the hand is behind the sleeve, whose cuff covers its wrist
slot.add({ joint: 'Forearm', name: 'hand' });
region.add({ slot: 'hand', name: 'hand', files: ['lamplighter/hand.png'] });
region.place({ slot: 'hand', region: 'hand', translation: [0.6, 0], size: [0.3, 0.3] });
slot.add({ joint: 'Upper', name: 'sleeve' });
region.add({ slot: 'sleeve', name: 'sleeve', files: ['lamplighter/sleeve.png'] });
region.place({ slot: 'sleeve', region: 'sleeve', translation: [0.55, 0], size: [1.5, 0.5] });

// The sleeve becomes a mesh that follows its paint. The outline has 12 points, numbered from 0 and
// anticlockwise. Its long lower side runs from point 1 to point 2, and its upper side from point 9
// to point 10. A view with Select > Vertex on shows the points.
region.trace({ slot: 'sleeve', threshold: 0, tolerance: 4, padding: 2, speck: 16 });
const LOWER: { from: number; to: number; x: Pair } = { from: 1, to: 2, x: [-0.08, 1.035] };
const UPPER: { from: number; to: number; x: Pair } = { from: 10, to: 9, x: [-0.11, 1.035] };

/** How far along a side a place is, from 0 at its start to 1 at its end. */
function share(x: number, [start, end]: Pair): number {
    return (x - start) / (end - start);
}

// A fixed edge runs across the sleeve at the elbow, and one to each side of it. Triangles never
// cross a fixed edge, so the sleeve bends along them. A side that gains a point is in two parts,
// and the next edge ends on the second.
const FOLDS = [ELBOW - 0.15, ELBOW, ELBOW + 0.15];
let next = 12;
for (const x of FOLDS) {
    region.add_point_on_edge({ slot: 'sleeve', edge: [LOWER.from, LOWER.to], share: share(x, LOWER.x) });
    region.draw_edge({ slot: 'sleeve', from: next, edge: [UPPER.from, UPPER.to], share: share(x, UPPER.x) });
    [LOWER.from, LOWER.x[0]] = [next, x];
    [UPPER.from, UPPER.x[0]] = [next + 1, x];
    next += 2;
}

// The bind weighs each point by how far the joints are from it inside the sleeve, which bends it
// over most of its length. This sleeve is to stay straight on both sides of the elbow, so the
// points of the outline follow one joint alone. Those of the three edges follow both, and go over
// from the upper arm to the forearm from one edge to the next.
region.bind({ slot: 'sleeve', joints: ['Upper', 'Forearm'] });
region.weigh({ slot: 'sleeve', points: [0, 1, 10, 11], joint: 'Upper', weight: 1 });
region.weigh({ slot: 'sleeve', points: [2, 3, 4, 5, 6, 7, 8, 9], joint: 'Forearm', weight: 1 });
[0.2, 0.5, 0.8].forEach((weight, fold) => {
    for (const [joint, part] of Object.entries({ Upper: 1 - weight, Forearm: weight })) {
        region.weigh({ slot: 'sleeve', points: [12 + 2 * fold, 13 + 2 * fold], joint, weight: part, normalize: false });
    }
});

// A point in the middle of the elbow, on its fixed edge. It takes its weights from the edge, and
// every other point keeps the weights it had.
region.add_point_on_edge({ slot: 'sleeve', edge: [14, 15], share: 0.5 });

// The second skin has another image on a mesh linked to the first, which has the same points and
// weights. An edit of the first changes both.
skin.add({ figure: 'Arm', name: 'winter' });
region.link({ slot: 'sleeve', to_skin: 'winter', name: 'sleeve', files: ['lamplighter/sleeve_winter.png'] });

/** Turn the forearm and key it. */
function bend(frame: number, turn: number): void {
    transform.place({ items: ['Forearm'], rotation: [0, 0, turn] });
    timeline.set({ items: ['Forearm'], frame });
}
timeline.range({ start: 1, end: 25 });
bend(1, 0);
bend(13, 70);
bend(25, 0);

project.save();
project.export_scene({ file: 'sleeve.glb' });
