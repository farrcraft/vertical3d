// Builds a cut-out figure of a lamplighter from images, keys it lifting its lantern over two
// seconds, and stands it before a wall, behind a crate. It wears a teal coat, and has a second skin
// with a plum coat and a hat. The script saves the project, exports the scene as glTF, USD and RIB,
// and renders the frame on which the lantern is highest.
//
// It reads its images from the folder lamplighter beside this file, so copy that folder into the
// project first.
//
// The figure is 3.6 units tall, stands on y = 0 and faces +x. Its joints rest with the near arm
// held straight out, the way the image of the sleeve is painted, and each image lies on the joint
// that moves it.

type Pair = [number, number];

/** Make a joint beneath another, with a bone this long. It rests at a place in the parent. */
function joint2d(name: string, parent: string, [x, y]: Pair, length: number): void {
    create.joint_2d({ parent, translation: [x, y, 0] });
    edit.rename({ name });
    joint.length({ items: [name], length });
}
create.figure({ name: 'Lamplighter' });
joint2d('Spine', 'root', [0, 1.3], 1);
joint2d('Head', 'Spine', [0.02, 1.1], 0.8);
joint2d('Arm', 'Spine', [0, 0.9], 0.6);
joint2d('Forearm', 'Arm', [0.6, 0], 0.55);
joint2d('Lantern', 'Forearm', [0.6, 0], 0.4);
joint2d('FarArm', 'Spine', [0.08, 0.9], 0.6);
joint2d('NearLeg', 'root', [0.12, 1.35], 0.6);
joint2d('FarLeg', 'root', [-0.2, 1.35], 0.6);

/** An image of the folder. */
function file(name: string): string {
    return `lamplighter/${name}.png`;
}

/** Where an image lies on its joint, from its bottom left corner to its top right one. */
type Box = [left: number, bottom: number, right: number, top: number];

/** Put a slot in front of the others that shows an image. */
function part(name: string, on: string, image: string, [left, bottom, right, top]: Box): void {
    slot.add({ joint: on, name });
    region.add({ slot: name, name, files: [file(image)] });
    place(name, [left, bottom, right, top]);
}

/** Lay a slot's region over a box. The region is the default skin's unless another is named. */
function place(name: string, [left, bottom, right, top]: Box, skin = 'default'): void {
    region.place({
        slot: name,
        region: name,
        skin,
        translation: [(left + right) / 2, (bottom + top) / 2],
        size: [right - left, top - bottom],
    });
}

// The parts from the back to the front. Three of them blend with what is behind them: the shade
// round the feet darkens it, the glow of the lantern lights it, and the mist veils it.
const COAT: Box = [-0.7, -0.8, 0.7, 1.2];
const HEAD: Box = [-0.5, -0.2, 0.6, 1.1];
part('shade', 'root', 'shade', [-1.2, -0.25, 1.2, 0.25]);
slot.blend({ slot: 'shade', blend: 'multiply' });
part('far arm', 'FarArm', 'arm_back', [-0.25, -1.3, 0.25, 0.2]);
part('far leg', 'FarLeg', 'leg', [-0.25, -1.4, 0.45, 0.2]);
slot.color({ slot: 'far leg', color: [0.7, 0.7, 0.8] });
part('near leg', 'NearLeg', 'leg', [-0.25, -1.4, 0.45, 0.2]);
part('coat', 'Spine', 'coat', COAT);
part('head', 'Head', 'head', HEAD);
part('lantern', 'Lantern', 'lantern', [-0.3, -1, 0.3, 0.1]);
part('hand', 'Lantern', 'hand', [-0.15, -0.15, 0.15, 0.15]);
part('sleeve', 'Arm', 'sleeve', [-0.2, -0.25, 1.3, 0.25]);
part('glow', 'Lantern', 'glow', [-1.2, -1.8, 1.2, 0.6]);
slot.blend({ slot: 'glow', blend: 'additive' });
part('mist', 'root', 'mist', [-1.8, -0.2, 1.8, 0.6]);
slot.blend({ slot: 'mist', blend: 'screen' });

// The sleeve is one image over two joints, so it becomes a mesh that bends at the elbow. Its points
// are two rows along the arm, and each pair shares the weights that take it from one joint to the
// other round the elbow, which is 0.6 along.
const COLUMNS = [-0.2, 0.2, 0.4, 0.5, 0.6, 0.7, 0.8, 1, 1.3];
const points = COLUMNS.flatMap((x): Pair[] => [
    [x, -0.25],
    [x, 0.25],
]);
const triangles = COLUMNS.slice(1).flatMap((_, index) => {
    const first = 2 * index;
    return [first, first + 2, first + 3, first, first + 3, first + 1];
});
region.mesh({ slot: 'sleeve', points, triangles });
region.bind({ slot: 'sleeve', joints: ['Arm', 'Forearm'] });
COLUMNS.forEach((x, index) => {
    const weight = Math.min(1, Math.max(0, (x - 0.4) / 0.4));
    for (const [name, share] of Object.entries({ Arm: 1 - weight, Forearm: weight })) {
        region.weigh({ slot: 'sleeve', points: [2 * index, 2 * index + 1], joint: name, weight: share, normalize: false });
    }
});

// The second skin has a coat and a head of its own under the names the slots show. Its sleeve is a
// mesh linked to the first, so it bends by the same weights. What it leaves out is as in the first.
skin.add({ figure: 'Lamplighter', name: 'winter' });
region.add({ slot: 'coat', name: 'coat', skin: 'winter', files: [file('coat_winter')] });
place('coat', COAT, 'winter');
region.add({ slot: 'head', name: 'head', skin: 'winter', files: [file('head_winter')] });
place('head', HEAD, 'winter');
region.link({ slot: 'sleeve', skin: 'default', to_skin: 'winter', name: 'sleeve', files: [file('sleeve_winter')] });

/**
 * Turn the figure's joints and key them.
 *
 * @param sway how far the lantern hangs from straight down
 */
function hold(frame: number, spine: number, head: number, arm: number, forearm: number, sway: number): void {
    // each turns with the joints above it, so the lantern takes their turns off to hang
    const turns = { Spine: spine, Head: head, Arm: arm, Forearm: forearm, Lantern: sway - spine - arm - forearm, FarArm: -8 - 2 * spine };
    for (const [name, turn] of Object.entries(turns)) {
        transform.place({ items: [name], rotation: [0, 0, turn] });
    }
    timeline.set({ items: Object.keys(turns), frame });
}
timeline.range({ start: 1, end: 49 });
hold(1, -2, -6, -62, 38, 0);
hold(13, 0, 2, -40, 42, -9);
hold(25, 3, 9, -14, 46, 0);
hold(37, 0, 2, -40, 42, 9);
hold(49, -2, -6, -62, 38, 0);

/** Make a box that wears a color of its own, from one corner to the other. */
function box(name: string, from: [number, number, number], to: [number, number, number], color: [number, number, number]): void {
    const middle = (axis: 0 | 1 | 2): number => (from[axis] + to[axis]) / 2;
    create.poly.cube();
    edit.rename({ name });
    transform.place({
        items: [name],
        translation: [middle(0), middle(1), middle(2)],
        scale: [to[0] - from[0], to[1] - from[1], to[2] - from[2]],
    });
    material.create({ name });
    material.set({ material: name, input: 'base_color', color });
    material.set({ material: name, input: 'specular_roughness', value: 0.8 });
    material.assign({ items: [name], material: name });
}
// The figure stands on the plane z = 0. It shows its own colors, whatever lights the scene, and
// casts its shadow on the wall. For a lit one,
// add figure.lit({ figure: 'Lamplighter', lit: true }).
box('Ground', [-8, -0.2, -2], [8, 0, 6], [0.2, 0.2, 0.26]);
box('Wall', [-8, 0, -2], [8, 7, -1.6], [0.3, 0.34, 0.5]);
box('Crate', [-1.75, 0, 0.3], [-0.55, 0.9, 1.3], [0.45, 0.26, 0.12]);

// a camera or a light with no rotation faces +z, so both are turned to face the figure from +z
create.perspective.camera({ translation: [0.3, 2, 9], rotation: [2, 180, 0], fov: 32, extent: 3, near: 0.1, far: 100 });
edit.rename({ name: 'Shot' });
create.light.distant({ translation: [4, 6, 6], rotation: [28, 215, 0] });
edit.rename({ name: 'Moon' });
edit.set({ items: ['Moon'], path: 'emission.intensity', value: 2 });

// the timeline goes to the third key, where the lantern is highest. The RIB file shows that frame
timeline.playback.first_key({ items: ['Arm'] });
timeline.playback.next_key({ items: ['Arm'] });
timeline.playback.next_key({ items: ['Arm'] });
project.save();
for (const extension of ['glb', 'usda', 'rib']) {
    project.export_scene({ file: `lamplighter.${extension}` });
}

// A batch renders every frame of the timeline, so the timeline is that one frame while it starts.
timeline.range({ start: 25, end: 25 });
render.batch();
edit.undo();
