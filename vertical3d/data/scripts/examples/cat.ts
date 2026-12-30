// Models a tabby cat as one mesh, gives it joints, binds the mesh to them with automatic weights,
// and keys it over four seconds. It stands, stretches, stands, sits and lifts a paw, and stands
// again. The script then saves the project and exports the scene as glTF and as USD.
//
// The cat is as large as a real one, in metres. It stands on y = 0 and faces +z, the way a glTF
// asset faces, so its left side is at +x.
//
// The whole mesh grows out of one cube by extrudes. The script keeps the number and the place of
// each vertex, so it can move each to where the shape needs it. An extrude copies the vertices on
// the outline of its faces, in the order it walks the outline, and numbers the copies after the
// vertices there are. It then adds a face for each edge of the outline, numbered the same way.

type Point = [number, number, number];

/** The entry of a list at a place, counted from its end when the place is below 0. */
function at<T>(list: T[], place: number): T {
    const found = list.at(place);
    if (found === undefined) {
        throw new Error(`a list of ${list.length} has nothing at ${place}`);
    }
    return found;
}

/** A point moved along a direction. */
function along(from: Point, direction: Point, length = 1): Point {
    return [from[0] + direction[0] * length, from[1] + direction[1] * length, from[2] + direction[2] * length];
}

/** The sine and the cosine of an angle in degrees. */
function turned(degrees: number): [number, number] {
    return [Math.sin((degrees * Math.PI) / 180), Math.cos((degrees * Math.PI) / 180)];
}

/** The direction this many degrees up from forward, in the plane the spine lies in. */
function rising(degrees: number): Point {
    const [up, forward] = turned(degrees);
    return [0, up, forward];
}

// The colours. A material on some faces is one colour in every format the scene is exported to.
const COLORS: Record<string, Point> = {
    Fur: [0.72, 0.3, 0.08],
    Stripes: [0.3, 0.09, 0.02],
    Cream: [0.85, 0.72, 0.55],
    Skin: [0.72, 0.3, 0.26],
    Iris: [0.5, 0.6, 0.06],
    Pupil: [0.008, 0.008, 0.01],
};
for (const [name, color] of Object.entries(COLORS)) {
    material.create({ name });
    material.set({ material: name, input: 'base_color', color });
    material.set({ material: name, input: 'specular_roughness', value: name === 'Iris' || name === 'Pupil' ? 0.1 : 0.7 });
}

// The cube becomes the end of the tail. Its front is face 4. Splitting that face's edges twice
// gives it sixteen corners, which are numbered here from the top left of the cat, round by its
// left side, its belly and its right side.
create.poly.cube();
edit.rename({ name: 'Cat' });
transform.poly.split_edge({ parts: ['Cat.e[16:19]'] });
transform.poly.split_edge();
transform.poly.shade_smooth({ parts: ['Cat.f[0:5]'] });
material.assign({ items: ['Cat'], material: 'Fur' });
const FRONT = [5, 15, 8, 12, 4, 16, 11, 19, 7, 17, 10, 14, 6, 18, 9, 13];
const BACK = [2, 1, 0, 3];

/** Where each vertex is, by its number. */
const places: Point[] = [];
/** A corner of the cube's front or back, from the top left round as FRONT goes. */
function corner(index: number, z: number): Point {
    return [index % 4 < 2 ? 0.5 : -0.5, index % 4 === 0 || index % 4 === 3 ? 0.5 : -0.5, z];
}
FRONT.forEach((vertex, index) => {
    const share = (index % 4) / 4;
    const from = corner(Math.floor(index / 4), 0.5);
    const to = corner(Math.floor(index / 4) + 1, 0.5);
    places[vertex] = along(along([0, 0, 0], from, 1 - share), to, share);
});
BACK.forEach((vertex, index) => {
    places[vertex] = corner(index, -0.5);
});
let faceCount = 6;

/** A vertex of some faces, and where it lies on a disc of radius 1. */
interface Spot {
    vertex: number;
    disc: [number, number];
}
/** Some faces to grow as one. */
interface Patch {
    /** The numbers of the faces. */
    faces: number[];
    spots: Spot[];
    /** The edges of the outline, in the order an extrude walks them. */
    outline: [Spot, Spot][];
}

/** The names of some faces. */
function named(faces: number[]): string[] {
    return faces.map((face) => `Cat.f[${face}]`);
}

/** Lay the vertices of a patch on an ellipse, whose two half axes are given. */
function lay(patch: Patch, centre: Point, first: Point, second: Point): void {
    for (const { vertex, disc } of patch.spots) {
        const to = along(along(centre, first, disc[0]), second, disc[1]);
        transform.poly.move({ parts: [`Cat.v[${vertex}]`], offset: along(to, at(places, vertex), -1) });
        places[vertex] = to;
    }
}

/**
 * Pull a patch out onto an ellipse. The faces it leaves behind it are given back, one for each
 * edge.
 */
function grow(patch: Patch, centre: Point, first: Point, second: Point): number[] {
    transform.poly.extrude_face({ parts: named(patch.faces) });
    for (const spot of new Set(patch.outline.flat())) {
        places.push(at(places, spot.vertex));
        spot.vertex = places.length - 1;
    }
    lay(patch, centre, first, second);
    return patch.outline.map(() => faceCount++);
}

// The tail, from its root to its end: how far up from backward each length of it runs.
const TAIL_RISE = [14, 26, 42, 56, 66, 72, 74, 70, 60, 46, 32];
const tail: Point[] = [[0, 0.226, -0.187]];
for (const rise of TAIL_RISE) {
    tail.push(along(at(tail, -1), rising(180 - rise), 0.024));
}

/**
 * A ring round the body: its height, its place from back to front, how it is tilted, and its
 * half axes.
 */
type Ring = [y: number, z: number, tilt: number, wide: number, high: number];
const RINGS: Ring[] = [
    ...TAIL_RISE.map((rise, index): Ring => {
        const [, y, z] = at(tail, index + 1);
        const wide = 0.013 - 0.0004 * index;
        return [y, z, -rise, wide, wide];
    }).toReversed(),
    // the rump and the belly
    [0.224, -0.19, -12, 0.018, 0.018],
    [0.214, -0.176, -8, 0.036, 0.036],
    [0.205, -0.155, -4, 0.047, 0.048],
    [0.2, -0.125, 0, 0.052, 0.055],
    [0.197, -0.095, 0, 0.052, 0.057],
    [0.194, -0.065, 0, 0.05, 0.056],
    [0.191, -0.03, 0, 0.049, 0.055],
    [0.189, 0.005, 0, 0.05, 0.057],
    // the chest and the shoulders
    [0.188, 0.04, 0, 0.051, 0.06],
    [0.189, 0.068, 2, 0.051, 0.062],
    [0.191, 0.096, 6, 0.049, 0.061],
    [0.197, 0.122, 14, 0.044, 0.056],
    // the neck
    [0.21, 0.145, 26, 0.038, 0.048],
    [0.227, 0.163, 36, 0.034, 0.041],
    [0.246, 0.178, 36, 0.034, 0.038],
    // the head
    [0.262, 0.192, 24, 0.041, 0.04],
    [0.273, 0.208, 12, 0.049, 0.046],
    [0.277, 0.227, 4, 0.053, 0.048],
    [0.276, 0.245, 0, 0.051, 0.045],
    [0.272, 0.26, -4, 0.044, 0.038],
    [0.265, 0.272, -6, 0.032, 0.028],
    [0.259, 0.283, -4, 0.022, 0.0195],
    [0.257, 0.292, 0, 0.016, 0.013],
    [0.26, 0.297, 0, 0.007, 0.0055],
];
/** The rings the parts of the body start at. */
const RUMP = TAIL_RISE.length;
const CHEST = RUMP + 8;
const HEAD = RUMP + 15;

// what is left of the cube closes the end of the tail
const end = at(tail, -1);
const endRise = at(TAIL_RISE, -1);
const endUp = along([0, 0, 0], rising(90 - endRise), 0.005);
const cap = BACK.map((vertex, index): Spot => {
    const [left, up] = corner(index, 0);
    return { vertex, disc: [left, up] };
});
lay({ faces: [0], spots: cap, outline: [] }, along(end, rising(180 - endRise), 0.006), [0.005, 0, 0], endUp);
const around = FRONT.map((vertex, index): Spot => {
    const [up, left] = turned(45 - 22.5 * index);
    return { vertex, disc: [left, up] };
});
const body: Patch = { faces: [4], spots: around, outline: around.map((spot, index) => [spot, at(around, (index + 1) % 16)]) };
lay(body, along(end, rising(180 - endRise), 0.004), [0.005, 0, 0], endUp);

/** The vertices of each ring, and the faces between it and the ring before it. */
const rings = RINGS.map(([y, z, tilt, wide, high]) => {
    const faces = grow(body, [0, y, z], [wide, 0, 0], along([0, 0, 0], rising(tilt + 90), high));
    return { faces, vertices: around.map((spot) => spot.vertex) };
});

/** Faces between a ring and the one before it, by the corners of a ring they lie after. */
function band(ring: number, sides: number[]): number[] {
    return sides.map((side) => at(at(rings, ring).faces, side));
}

/**
 * Where a point of a square, two across, goes on a disc: a side of the square becomes a quarter
 * of the rim.
 */
function rounded(across: number, up: number): [number, number] {
    const reach = Math.max(Math.abs(across), Math.abs(up));
    if (reach === 0) {
        return [0, 0];
    }
    if (Math.abs(across) >= Math.abs(up)) {
        const [sine, cosine] = turned((45 * up) / reach);
        return [Math.sign(across) * cosine * reach, sine * reach];
    }
    const [sine, cosine] = turned((45 * across) / reach);
    return [sine * reach, Math.sign(up) * cosine * reach];
}

/**
 * The faces between two rings and two of their corners. On the disc they are laid on, the first
 * axis runs to the front ring, and the second to the first of the corners.
 */
function between(from: number, to: number, corners: number[]): Patch {
    const grid = rings.slice(from, to + 1).map(({ vertices }, row) =>
        corners.map((side, column): Spot => {
            const disc = rounded((2 * row) / (to - from) - 1, 1 - (2 * column) / (corners.length - 1));
            return { vertex: at(vertices, side), disc };
        }),
    );
    const found: { face: number; edges: [Spot, Spot][] }[] = [];
    for (let row = 1; row < grid.length; row++) {
        for (let column = 1; column < corners.length; column++) {
            // a face comes after the first of its two corners, whichever way round these are given
            const rise = (at(corners, column - 1) + 1) % 16 === at(corners, column);
            const [start, stop] = rise ? [column - 1, column] : [column, column - 1];
            const [back, front] = [at(grid, row - 1), at(grid, row)];
            const loop = [at(front, stop), at(front, start), at(back, start), at(back, stop)];
            found.push({
                face: at(at(rings, from + row).faces, at(corners, start)),
                edges: loop.map((spot, index) => [spot, at(loop, (index + 1) % 4)]),
            });
        }
    }
    // an extrude walks the faces by number, and an edge that two of them share is not on the
    // outline
    found.sort((one, other) => one.face - other.face);
    const edges = found.flatMap((each) => each.edges);
    return {
        faces: found.map((each) => each.face),
        spots: grid.flat(),
        outline: edges.filter(([start, stop]) => !edges.some(([first, second]) => first === stop && second === start)),
    };
}

// The coat: stripes over the back and the head and round the tail, and a pale belly, throat and
// chin.
const OVER = [10, 11, 12, 13, 14, 15, 0, 1];
const UNDER = [4, 5, 6, 7];
const striped = [0, 1, 4, 7, 10].flatMap((ring) => at(rings, ring).faces);
for (const ring of [RUMP + 3, RUMP + 5, RUMP + 7, RUMP + 9, RUMP + 11, RUMP + 13]) {
    striped.push(...band(ring, OVER));
}
for (const ring of [HEAD, HEAD + 1, HEAD + 2]) {
    striped.push(...band(ring, [13, 14]));
}
for (const ring of [HEAD + 3, HEAD + 4]) {
    striped.push(...band(ring, [12, 15]));
}
material.assign_faces({ parts: ['Cat.f[0:5]', ...named(striped)], material: 'Stripes' });
const pale: number[] = [];
for (let ring = RUMP + 2; ring < HEAD + 7; ring++) {
    pale.push(...band(ring, UNDER));
}
for (let ring = HEAD + 7; ring < RINGS.length; ring++) {
    pale.push(...at(rings, ring).faces);
}
material.assign_faces({ parts: named(pale), material: 'Cream' });
material.assign_faces({ parts: named(body.faces), material: 'Skin' });

/**
 * A ring round a leg: its height, its place from back to front, how far it leans forward, and
 * its half axes.
 */
type Section = [y: number, z: number, lean: number, deep: number, wide: number];
const FORELEG: Section[] = [
    [0.155, 0.084, -5, 0.031, 0.0175],
    [0.132, 0.074, -12, 0.023, 0.016],
    [0.113, 0.068, -8, 0.019, 0.0145],
    [0.095, 0.07, 6, 0.0155, 0.013],
    [0.07, 0.075, 8, 0.0125, 0.0115],
    [0.048, 0.079, 6, 0.0115, 0.011],
    [0.034, 0.082, 15, 0.0125, 0.012],
    [0.022, 0.09, 25, 0.019, 0.015],
    [0.01, 0.094, 10, 0.0215, 0.0165],
    [0, 0.094, 0, 0.0185, 0.0135],
];
const HIND_LEG: Section[] = [
    [0.165, -0.112, 12, 0.043, 0.02],
    [0.14, -0.1, 18, 0.036, 0.019],
    [0.118, -0.094, 0, 0.027, 0.0165],
    [0.1, -0.102, -35, 0.019, 0.0135],
    [0.082, -0.117, -40, 0.0145, 0.0115],
    [0.066, -0.131, -25, 0.0125, 0.0105],
    [0.052, -0.135, 5, 0.0115, 0.01],
    [0.034, -0.131, 12, 0.0115, 0.0105],
    [0.021, -0.123, 25, 0.019, 0.0145],
    [0.01, -0.118, 10, 0.0225, 0.016],
    [0, -0.118, 0, 0.0195, 0.0135],
];
/** How far each leg is from the middle of the cat. */
const LEG = 0.034;

/** Grow a leg down from a flank, from the flank's outer corner in under the belly. */
function leg(flank: Patch, side: number, sections: Section[]): void {
    sections.forEach(([y, z, lean, deep, wide], index) => {
        const faces = grow(flank, [side * LEG, y, z], along([0, 0, 0], rising(lean), deep), [side * wide, 0, 0]);
        const coat = index % 2 === 1 ? 'Stripes' : 'Fur';
        const sock = index > sections.length - 5;
        material.assign_faces({ parts: named([...faces, ...flank.faces]), material: sock ? 'Cream' : coat });
    });
}

/** Grow a flat ring of an ear, which is pink in front. */
function ear(patch: Patch, side: number, [out, y, z]: Point, size: number): void {
    const faces = grow(patch, [side * out, y, z], [0, 0.001, 0.01 * size], [-side * 0.017 * size, 0.008 * size, 0]);
    const inner = faces.filter((_, index) => at(patch.outline, index).every((spot) => spot.disc[0] > 0));
    material.assign_faces({ parts: named(inner), material: 'Skin' });
}

/** Grow a part of an eye, which looks forward, up and out. */
function eye(patch: Patch, side: number, name: string, out: number, wide: number, high: number): void {
    const centre = along([side * 0.0245, 0.285, 0.2745], [side * 0.45, 0.45, 0.77], out);
    grow(patch, centre, [-side * 0.86 * wide, 0, 0.5 * wide], [-side * 0.22 * high, 0.89 * high, -0.39 * high]);
    material.assign_faces({ parts: named(patch.faces), material: name });
}

for (const side of [1, -1]) {
    // the same corners on the other side of the cat
    const mirrored = (corners: number[]): number[] => corners.map((each) => (side > 0 ? each : (28 - each) % 16));
    leg(between(CHEST, CHEST + 3, mirrored([2, 3, 4, 5])), side, FORELEG);
    leg(between(RUMP + 2, RUMP + 5, mirrored([1, 2, 3, 4, 5])), side, HIND_LEG);
    const top = between(HEAD + 1, HEAD + 2, mirrored([15, 0, 1]));
    ear(top, side, [0.036, 0.325, 0.216], 0.7);
    ear(top, side, [0.043, 0.347, 0.218], 0.12);
    const brow = between(HEAD + 4, HEAD + 6, mirrored([15, 0, 1]));
    eye(brow, side, 'Iris', 0, 0.0105, 0.0105);
    eye(brow, side, 'Pupil', 0.002, 0.0035, 0.0085);
}

// The skeleton is one tree of joints. Each is given by its place in the world, and made by its
// place from its parent.
const joints = new Map<string, Point>();
function bone(name: string, parent: string, place: Point): void {
    create.joint({ parent, translation: along(place, joints.get(parent) ?? [0, 0, 0], -1) });
    edit.rename({ name });
    joints.set(name, place);
}
bone('Hips', '', [0, 0.205, -0.13]);
bone('Spine', 'Hips', [0, 0.205, -0.045]);
bone('Chest', 'Spine', [0, 0.2, 0.05]);
bone('Neck', 'Chest', [0, 0.212, 0.14]);
bone('Head', 'Neck', [0, 0.262, 0.19]);
const SPINE = [...joints.keys()];
const TAIL = ['Tail1', 'Tail2', 'Tail3', 'Tail4', 'Tail5'];
TAIL.forEach((name, index) => bone(name, index === 0 ? 'Hips' : at(TAIL, index - 1), at(tail, 2 * index)));
bone('Arm.L', 'Chest', [LEG, 0.168, 0.096]);
bone('Forearm.L', 'Arm.L', [LEG, 0.113, 0.066]);
bone('Paw.L', 'Forearm.L', [LEG, 0.04, 0.081]);
bone('Thigh.L', 'Hips', [LEG, 0.185, -0.118]);
bone('Shin.L', 'Thigh.L', [LEG, 0.118, -0.082]);
bone('Foot.L', 'Shin.L', [LEG, 0.062, -0.135]);
bone('Toes.L', 'Foot.L', [LEG, 0.018, -0.127]);
type Fore = [upper: string, lower: string, last: string];
type Hind = [upper: string, lower: string, last: string, toes: string];
const FORE: Fore = ['Arm.L', 'Forearm.L', 'Paw.L'];
const HIND: Hind = ['Thigh.L', 'Shin.L', 'Foot.L', 'Toes.L'];
const LEGS = [...FORE, ...HIND];
/** The name of a joint of the left side, or of the one across from it. */
function sided(name: string, side: string): string {
    return name.replace('.L', side);
}

// Each joint is turned so that one of its axes runs along its bone. No bone runs to the side, so
// the x of each joint still runs across the cat, and a turn about it bends the joint as a knee
// bends.
joint.orient({ items: SPINE, axis: 'z' });
joint.orient({ items: TAIL, axis: '-z' });
joint.orient({ items: LEGS, axis: '-y' });
joint.length({ items: ['Head'], length: 0.09 });
joint.length({ items: ['Tail5'], length: 0.07 });
joint.length({ items: ['Paw.L', 'Toes.L'], length: 0.035 });
joint.mirror({ items: ['Arm.L', 'Thigh.L'], across: 'x' });
const RIG = [...SPINE, ...TAIL, ...LEGS, ...LEGS.map((name) => sided(name, '.R'))];

// The mesh is bound where it stands. A game moves a point by four joints at most, so each point
// keeps the four that move it most, and a game then shows the cat as the editor does.
deform.bind({ item: 'Cat', joints: RIG, resolution: 96 });
// a leg bends without the flank and the belly, which are close to its bones
const trunk = rings.flatMap(({ vertices }) => vertices.map((vertex) => `Cat.v[${vertex}]`));
for (const side of ['.L', '.R']) {
    for (const name of LEGS) {
        const upper = name === FORE[0] || name === HIND[0];
        weight.scale({ parts: trunk, group: sided(name, side), factor: upper ? 0.35 : 0 });
    }
}
for (let pass = 0; pass < 3; pass++) {
    weight.smooth({ item: 'Cat' });
}
weight.limit({ item: 'Cat', count: 4 });

/** A place or a direction seen from the side of the cat. */
type Flat = [up: number, forward: number];
/**
 * Where a leg's last joint is, the wrist or the toes, and how far its foot is tipped forward
 * from rest.
 */
interface Reach {
    to: Flat;
    tip: number;
}
interface Stance {
    fore: Reach;
    hind: Reach;
}
/**
 * How the cat holds itself on a frame. Each turn is in degrees, about x where nothing else is
 * said.
 */
interface Pose {
    frame: number;
    /** How far the hips are above and before where they rest. */
    hips: Flat;
    /** The turns of the joints of the spine, from the hips to the head. */
    spine: number[];
    /** The turn of the head to its left. */
    look: number;
    /** The tilt of the head to its right. */
    tilt: number;
    /** The turns of the joints of the tail, and how far each curls to the cat's right. */
    tail: number[];
    curl: number;
    left: Stance;
    right: Stance;
}

/** Turn a vector in the plane the spine lies in. */
function tipped([up, forward]: Flat, degrees: number): Flat {
    const [sine, cosine] = turned(degrees);
    return [up * cosine - forward * sine, up * sine + forward * cosine];
}
/** The way from one place to another. */
function toward(from: Flat, to: Flat): Flat {
    return [to[0] - from[0], to[1] - from[1]];
}
/** The angle of a vector from upright towards the front, in degrees. */
function angle([up, forward]: Flat): number {
    return (Math.atan2(forward, up) * 180) / Math.PI;
}
/** The same turn by at most half a turn. */
function shortest(degrees: number): number {
    return ((((degrees + 180) % 360) + 360) % 360) - 180;
}
/** Where a joint rests, seen from the side. */
function rest(name: string): Flat {
    const [, up, forward] = joints.get(name) ?? [0, 0, 0];
    return [up, forward];
}

/**
 * The turns of the three joints of a leg that put the last of them at a place, with the foot
 * tipped.
 */
function bent([upper, lower, last]: [string, string, string], above: string[], pose: Pose, to: Flat, tip: number): number[] {
    // where the leg hangs from, once the joints above it have turned
    let hangs = rest(upper);
    let carried = 0;
    for (const name of above) {
        const by = at(pose.spine, SPINE.indexOf(name));
        const pivot = rest(name);
        const arm = tipped(toward(pivot, hangs), by);
        hangs = [pivot[0] + arm[0], pivot[1] + arm[1]];
        carried += by;
    }
    hangs = [hangs[0] + pose.hips[0], hangs[1] + pose.hips[1]];

    // the two bones and the line from where the leg hangs to the place make a triangle
    const thigh = toward(rest(upper), rest(lower));
    const shin = toward(rest(lower), rest(last));
    const [first, second] = [Math.hypot(...thigh), Math.hypot(...shin)];
    const line = toward(hangs, to);
    const reach = Math.hypot(...line);
    if (reach > first + second || reach < Math.abs(first - second)) {
        throw new Error(`${last} cannot reach ${to.join(', ')} on frame ${pose.frame}, which is ${reach} from ${upper}`);
    }
    const fold = (Math.acos((first * first + reach * reach - second * second) / (2 * first * reach)) * 180) / Math.PI;
    // the leg folds to the side it folds to at rest
    const side = Math.sign(shortest(angle(thigh) - angle(toward(rest(upper), rest(last)))));
    const turnUpper = shortest(angle(line) + side * fold - angle(thigh));
    const turnLower = shortest(angle(toward(tipped(thigh, turnUpper), line)) - angle(shin));
    return [turnUpper - carried, turnLower - turnUpper, tip - turnLower];
}

/** The turns of the joints of the legs of a side, in the order of LEGS. */
function legs(pose: Pose, { fore, hind }: Stance): number[] {
    // the toes are what is placed, so the heel is found from the foot between, and they stay flat
    const [upper, lower, last, toes] = HIND;
    const foot = tipped(toward(rest(last), rest(toes)), hind.tip);
    return [
        ...bent(FORE, ['Chest', 'Spine', 'Hips'], pose, fore.to, fore.tip),
        ...bent([upper, lower, last], ['Hips'], pose, toward(foot, hind.to), hind.tip),
        -hind.tip,
    ];
}

/** Key every joint where a pose puts it. */
function hold(pose: Pose): void {
    const turn = (name: string, x: number, y = 0, z = 0): void => {
        edit.set({ items: [name], path: 'rotation.x', value: x });
        edit.set({ items: [name], path: 'rotation.y', value: y });
        edit.set({ items: [name], path: 'rotation.z', value: z });
    };
    // the neck and the head share a look to the side
    const share: Record<string, number> = { Neck: 0.4, Head: 0.6 };
    SPINE.forEach((name, index) => {
        turn(name, at(pose.spine, index), pose.look * (share[name] ?? 0), name === 'Head' ? pose.tilt : 0);
    });
    TAIL.forEach((name, index) => turn(name, at(pose.tail, index), pose.curl));
    legs(pose, pose.left).forEach((by, index) => turn(at(LEGS, index), by));
    legs(pose, pose.right).forEach((by, index) => turn(sided(at(LEGS, index), '.R'), by));
    edit.set({ items: ['Hips'], path: 'translation.y', value: pose.hips[0] });
    edit.set({ items: ['Hips'], path: 'translation.z', value: pose.hips[1] });
    timeline.set({ items: RIG, frame: pose.frame });
}

const STANDING: Stance = { fore: { to: [0.04, 0.081], tip: 0 }, hind: { to: [0.018, -0.127], tip: 0 } };
const REACHING: Stance = { fore: { to: [0.036, 0.165], tip: 0 }, hind: STANDING.hind };
const SEATED: Stance = { fore: { to: [0.04, 0.062], tip: 0 }, hind: { to: [0.018, -0.018], tip: -66 } };
const LIFTED: Stance = { fore: { to: [0.125, 0.172], tip: -25 }, hind: SEATED.hind };
const stand: Pose = {
    frame: 1,
    hips: [0, 0],
    spine: [0, 0, 0, 0, 0],
    look: 0,
    tilt: 0,
    tail: [0, 0, 0, 0, 0],
    curl: 0,
    left: STANDING,
    right: STANDING,
};
const stretch: Pose = {
    ...stand,
    frame: 25,
    hips: [0.008, -0.015],
    spine: [14, 8, -2, -24, -12],
    tail: [6, 4, 0, -4, -8],
    curl: 10,
    left: REACHING,
    right: REACHING,
};
const sit: Pose = {
    ...stand,
    frame: 61,
    hips: [-0.138, 0.025],
    spine: [-32, -6, 8, 6, 24],
    tail: [-1, -5, -15, -3, 22],
    curl: 24,
    left: SEATED,
    right: SEATED,
};
const greet: Pose = { ...sit, frame: 73, look: 28, tilt: 12, left: LIFTED };

/** The pose halfway between two, with each foot halfway along a straight line. */
function halfway(one: Pose, other: Pose): Pose {
    const mean = (first: number, second: number): number => (first + second) / 2;
    const means = (first: number[], second: number[]): number[] => first.map((value, index) => mean(value, at(second, index)));
    const flat = (first: Flat, second: Flat): Flat => [mean(first[0], second[0]), mean(first[1], second[1])];
    const reach = (first: Reach, second: Reach): Reach => ({ to: flat(first.to, second.to), tip: mean(first.tip, second.tip) });
    const stance = (first: Stance, second: Stance): Stance => ({
        fore: reach(first.fore, second.fore),
        hind: reach(first.hind, second.hind),
    });
    return {
        frame: mean(one.frame, other.frame),
        hips: flat(one.hips, other.hips),
        spine: means(one.spine, other.spine),
        look: mean(one.look, other.look),
        tilt: mean(one.tilt, other.tilt),
        tail: means(one.tail, other.tail),
        curl: mean(one.curl, other.curl),
        left: stance(one.left, other.left),
        right: stance(one.right, other.right),
    };
}

timeline.range({ start: 1, end: 97 });
const poses = [stand, stretch, { ...stand, frame: 41, curl: -8 }, sit, greet, { ...sit, frame: 85 }, { ...stand, frame: 97 }];
poses.forEach((pose, index) => {
    // between two keys each joint turns on its own, which takes a foot off the ground or into it.
    // The pose halfway is keyed as well, so that a foot strays by little
    if (index > 0) {
        hold(halfway(at(poses, index - 1), pose));
    }
    hold(pose);
});

// a camera with no rotation faces +z, so this one is turned to look back at the cat from its front
// and its left
create.perspective.camera({ translation: [0.8, 0.36, 0.95], rotation: [9, 220, 0], fov: 30, extent: 1, near: 0.05, far: 50 });
edit.rename({ name: 'Shot' });
create.light.distant({ translation: [1, 2, 1], rotation: [45, 160, 0] });
edit.rename({ name: 'Sun' });

project.save();
project.export_scene({ file: 'cat.glb' });
project.export_scene({ file: 'cat.usda' });
