// Builds an arm whose sleeve is two meshes that meet at the elbow, one teal and one plum. It welds
// them, so that they bend as one, weighs them by how far each joint is, paints the elbow, and bends
// the arm over a second. The script saves the project and exports the figure as glTF.
//
// It reads three images from the folder lamplighter beside this file, so copy that folder into the
// project first.
//
// The arm rests straight out along +x, the way the sleeves are painted. Its elbow is 0.6 units
// along and its wrist 1.1.

type Pair = [number, number];

/** Where the elbow and the wrist are along the arm. */
const ELBOW = 0.6;
const WRIST = 1.1;

/** How far the sleeves reach to each side of the arm, just past their paint. */
const HALF = 0.18;

/** Make a joint beneath another, with a bone this long. It rests at a place in the parent. */
function joint2d(name: string, parent: string, [x, y]: Pair, length: number): void {
    create.joint_2d({ parent, translation: [x, y, 0] });
    edit.rename({ name });
    joint.length({ items: [name], length });
}
create.figure({ name: 'Arm' });
joint2d('Upper', 'root', [0, 0], ELBOW);
joint2d('Forearm', 'Upper', [ELBOW, 0], WRIST - ELBOW);
joint2d('Hand', 'Forearm', [WRIST - ELBOW, 0], 0.2);

// the hand is behind the sleeve, whose cuff covers its wrist
slot.add({ joint: 'Hand', name: 'hand' });
region.add({ slot: 'hand', name: 'hand', files: ['lamplighter/hand.png'] });
region.place({ slot: 'hand', region: 'hand', translation: [0.1, 0], size: [0.3, 0.3] });

/**
 * Add a slot to a joint with a mesh of part of a sleeve. Both sleeves are painted in one outline,
 * on an image 1.5 units wide and 0.5 high whose left side is at -0.2. The mesh has three points at
 * each of some places along the arm, numbered upwards and from left to right.
 */
function sleeve(name: string, joint: string, file: string, at: number, columns: number[]): void {
    const points: Pair[] = [];
    const uvs: Pair[] = [];
    const triangles: number[] = [];
    columns.forEach((x, column) => {
        for (const [row, y] of [-HALF, 0, HALF].entries()) {
            points.push([x - at, y]);
            uvs.push([(x + 0.2) / 1.5, y / 0.5 + 0.5]);
            if (column > 0 && row > 0) {
                const corner = column * 3 + row;
                triangles.push(corner - 4, corner - 1, corner, corner - 4, corner, corner - 3);
            }
        }
    });
    slot.add({ joint, name });
    region.add({ slot: name, name, files: [file] });
    region.mesh({ slot: name, points, uvs, triangles });
}
sleeve('forearm', 'Forearm', 'lamplighter/sleeve_winter.png', ELBOW, [ELBOW, 0.7, 0.8, 0.9, 1.1, 1.3]);
sleeve('upper', 'Upper', 'lamplighter/sleeve.png', 0, [-0.2, 0.1, 0.3, 0.4, 0.5, ELBOW]);

// Each mesh is bound to the three joints where they stand, and weighed by itself. The weld then
// gives the points of the forearm that lie on the other mesh the weights it has there, and does so
// again after each change to either.
const JOINTS = ['Upper', 'Forearm', 'Hand'];
region.bind({ slot: 'upper', joints: JOINTS });
region.bind({ slot: 'forearm', joints: JOINTS });
region.weld({ slot: 'forearm', source_slot: 'upper', source: 'upper' });

// Weighed again, the two are measured as the one sleeve they make. A joint reaches the points of
// each mesh through the other.
weight.automatic({ slot: 'upper' });
weight.automatic({ slot: 'forearm' });

// The inside of the elbow creases where it bends. A stroke across it with the brush that smooths
// rounds it. The stroke reaches over the seam, and so changes both meshes.
weight.paint({
    slot: 'forearm',
    group: 'Forearm',
    stroke: [
        [ELBOW, -HALF, 0],
        [ELBOW, HALF, 0],
    ],
    brush: 'smooth',
    radius: 0.3,
    strength: 1,
});

/** Turn the forearm and the hand, and key them. */
function bend(frame: number, elbow: number, wrist: number): void {
    transform.place({ items: ['Forearm'], rotation: [0, 0, elbow] });
    transform.place({ items: ['Hand'], rotation: [0, 0, wrist] });
    timeline.set({ items: ['Forearm', 'Hand'], frame });
}
timeline.range({ start: 1, end: 25 });
bend(1, 0, 0);
bend(13, 60, 20);
bend(25, 0, 0);

project.save();
project.export_scene({ file: 'arm.glb' });
