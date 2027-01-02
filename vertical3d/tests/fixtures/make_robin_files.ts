// Draw the painted files of the editor's robin example into data/scripts/examples/robin, where
// robin.ts reads them.
//
// robin.psd is a bird on a branch, painted in layers. robin_repainted.psd is the same file after an
// artist worked on it: the wing is longer, the tail has another name, the leaf is gone and there is
// a berry. Each has the merged picture its layers show, which a test holds the figure to. A layer
// is drawn from flat shapes with a darker rim, in pixels of the canvas.
//
// Run from the root of the tree:
//   node vertical3d/tests/fixtures/make_robin_files.ts

import { mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { type Bounds, GROUP_END, groupStart, type LayerSettings, psd } from '../../../api/image/production/tests/generators/psd_layers.ts';

const OUT = join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'data', 'scripts', 'examples', 'robin');
/** How many pixels the canvas has a side. */
const SIZE = 200;
/** Samples along each side of a pixel. */
const SAMPLES = 4;
/** How wide the dark rim of a shape is. */
const RIM = 1.6;

type Point = readonly [x: number, y: number];
type Color = readonly [red: number, green: number, blue: number];
/** How far a point is outside a shape, below 0 inside it. */
type Distance = (at: Point) => number;

interface Shape {
    distance: Distance;
    color: Color;
    rim: number;
}

/** One layer, and how it shows in the merged picture. */
interface Layer {
    name: string;
    id: number;
    shapes: readonly Shape[];
    hidden?: boolean;
    /** From 0 to 255. */
    opacity?: number;
    multiply?: boolean;
}

/** A thick line with round ends, which is a circle when both ends are one point. */
function capsule(from: Point, to: Point, radius: number): Distance {
    const along: Point = [to[0] - from[0], to[1] - from[1]];
    const length = along[0] ** 2 + along[1] ** 2;
    return ([x, y]) => {
        const share = length > 0 ? Math.min(1, Math.max(0, ((x - from[0]) * along[0] + (y - from[1]) * along[1]) / length)) : 0;
        return Math.hypot(x - from[0] - share * along[0], y - from[1] - share * along[1]) - radius;
    };
}

function circle(centre: Point, radius: number): Distance {
    return capsule(centre, centre, radius);
}

/** An ellipse, turned by an angle in degrees. The distance is close enough for its rim. */
function ellipse(centre: Point, half: Point, turn = 0): Distance {
    const [cos, sin] = [Math.cos((turn * Math.PI) / 180), Math.sin((turn * Math.PI) / 180)];
    return ([x, y]) => {
        const [across, down] = [x - centre[0], y - centre[1]];
        const at: Point = [(across * cos + down * sin) / half[0], (down * cos - across * sin) / half[1]];
        return (Math.hypot(at[0], at[1]) - 1) * Math.min(half[0], half[1]);
    };
}

/** A polygon whose corners are rounded by growing it. */
function polygon(corners: readonly Point[], round: number): Distance {
    return ([x, y]) => {
        let nearest = Infinity;
        let inside = false;
        corners.forEach((from, index) => {
            const to = corners[(index + 1) % corners.length] ?? from;
            nearest = Math.min(nearest, capsule(from, to, 0)([x, y]));
            if (from[1] > y !== to[1] > y && x < from[0] + ((y - from[1]) / (to[1] - from[1])) * (to[0] - from[0])) {
                inside = !inside;
            }
        });
        return (inside ? -nearest : nearest) - round;
    };
}

function shape(color: Color, distance: Distance, rim = RIM): Shape {
    return { distance, color, rim };
}

/** The red, green, blue and alpha of some shapes at each pixel of the canvas, the last in front. */
function draw(shapes: readonly Shape[]): Uint8Array {
    const out = new Uint8Array(SIZE * SIZE * 4);
    for (let pixel = 0; pixel < SIZE * SIZE; pixel++) {
        const sum = [0, 0, 0];
        let covered = 0;
        for (let sample = 0; sample < SAMPLES ** 2; sample++) {
            const at: Point = [
                (pixel % SIZE) + ((sample % SAMPLES) + 0.5) / SAMPLES,
                Math.floor(pixel / SIZE) + (Math.floor(sample / SAMPLES) + 0.5) / SAMPLES,
            ];
            const top = shapes.findLast((each) => each.distance(at) <= 0);
            if (top !== undefined) {
                const shade = top.distance(at) > -top.rim ? 0.6 : 1;
                top.color.forEach((channel, index) => (sum[index] = (sum[index] ?? 0) + channel * shade));
                covered++;
            }
        }
        if (covered > 0) {
            out.set([...sum.map((channel) => Math.round(channel / covered)), Math.round((covered / SAMPLES ** 2) * 255)], pixel * 4);
        }
    }
    return out;
}

/** The smallest rectangle that holds every pixel with paint. */
function boundsOf(pixels: Uint8Array): Bounds {
    const bounds: Bounds = [SIZE, SIZE, 0, 0];
    for (let pixel = 0; pixel < SIZE * SIZE; pixel++) {
        if ((pixels[pixel * 4 + 3] ?? 0) > 0) {
            const [x, y] = [pixel % SIZE, Math.floor(pixel / SIZE)];
            bounds[0] = Math.min(bounds[0], y);
            bounds[1] = Math.min(bounds[1], x);
            bounds[2] = Math.max(bounds[2], y + 1);
            bounds[3] = Math.max(bounds[3], x + 1);
        }
    }
    return bounds;
}

/** What is in the file from the back to the front: a layer, or a group and what is in it. */
type Entry = Layer | { group: string; id: number; holds: Entry[] };

function write(name: string, entries: Entry[]): void {
    const layers: LayerSettings[] = [];
    const merged = new Float64Array(SIZE * SIZE * 3);
    const add = (entry: Entry): void => {
        if ('holds' in entry) {
            layers.push(GROUP_END);
            entry.holds.forEach(add);
            layers.push(groupStart({ name: entry.group, id: entry.id }, 'pass'));
            return;
        }
        const pixels = draw(entry.shapes);
        const opacity = entry.opacity ?? 255;
        layers.push({
            name: entry.name,
            id: entry.id,
            bounds: boundsOf(pixels),
            compression: 'runs',
            hidden: entry.hidden === true,
            opacity,
            blend: entry.multiply === true ? 'mul ' : 'norm',
            paint: (channel, x, y) => pixels[(y * SIZE + x) * 4 + channel] ?? 0,
        });
        if (entry.hidden === true) {
            return;
        }
        merged.forEach((behind, at) => {
            const pixel = Math.floor(at / 3) * 4;
            const own = pixels[pixel + (at % 3)] ?? 0;
            const blended = entry.multiply === true ? (behind * own) / 255 : own;
            merged[at] = behind + (((blended - behind) * (pixels[pixel + 3] ?? 0)) / 255) * (opacity / 255);
        });
    };
    entries.forEach(add);
    writeFileSync(
        join(OUT, name),
        psd({ size: [SIZE, SIZE], layers, merged: (channel, x, y) => Math.round(merged[(y * SIZE + x) * 3 + channel] ?? 0) }),
    );
}

const WHITE: Color = [255, 255, 255];
const BARK: Color = [122, 88, 62];
const GREEN: Color = [104, 158, 76];
const BROWN: Color = [140, 104, 74];
const DARK: Color = [104, 76, 56];
const ORANGE: Color = [226, 104, 44];
const YELLOW: Color = [240, 184, 66];
const RED: Color = [204, 36, 48];
const INK: Color = [34, 28, 32];

/** The wing, whose feathers end at a place on the left. */
function wing(end: Point): Shape[] {
    return [shape(DARK, polygon([[100, 104], [92, 120], end, [74, 104]], 7)), shape(BROWN, ellipse([84, 109], [15, 8], -8), 0)];
}

/** The file, as it is first painted or as it is painted over. */
function robin(repainted: boolean): Entry[] {
    const leaf: Layer = { name: 'Leaf', id: 3, shapes: [shape(GREEN, ellipse([168, 148], [17, 8], -28))] };
    const berry: Layer = { name: 'Berry', id: 20, shapes: [shape(RED, circle([171, 86], 6.5)), shape(WHITE, circle([169, 84], 1.5), 0)] };
    return [
        { name: 'Paper [ignore]', id: 1, shapes: [shape(WHITE, () => -SIZE, 0)] },
        { name: 'Branch', id: 2, shapes: [shape(BARK, capsule([12, 172], [188, 162], 6))] },
        ...(repainted ? [] : [leaf]),
        {
            group: 'Body',
            id: 4,
            holds: [
                {
                    name: repainted ? 'Tail feathers' : 'Tail',
                    id: 5,
                    shapes: [
                        shape(
                            DARK,
                            polygon(
                                [
                                    [66, 118],
                                    [22, 144],
                                    [30, 154],
                                    [74, 136],
                                ],
                                4,
                            ),
                        ),
                    ],
                },
                {
                    name: 'Legs',
                    id: 6,
                    shapes: [shape(YELLOW, capsule([88, 146], [86, 163], 2.5), 1), shape(YELLOW, capsule([104, 146], [106, 162], 2.5), 1)],
                },
                { name: 'Trunk', id: 7, shapes: [shape(BROWN, ellipse([95, 118], [42, 33], -14))] },
                { name: 'Breast', id: 8, shapes: [shape(ORANGE, ellipse([114, 114], [20, 25], 12), 0)] },
                {
                    name: 'Shade',
                    id: 9,
                    shapes: [shape([120, 104, 150], ellipse([92, 138], [28, 9], -8), 0)],
                    opacity: 128,
                    multiply: true,
                },
                { name: 'Wing [mesh]', id: 10, shapes: wing(repainted ? [34, 134] : [52, 126]) },
            ],
        },
        {
            group: 'Head',
            id: 11,
            holds: [
                { name: 'Skull', id: 12, shapes: [shape(BROWN, circle([128, 76], 25)), shape(ORANGE, ellipse([138, 84], [13, 14]), 0)] },
                {
                    name: 'Beak',
                    id: 13,
                    shapes: [
                        shape(
                            YELLOW,
                            polygon(
                                [
                                    [150, 74],
                                    [167, 80],
                                    [150, 84],
                                ],
                                2,
                            ),
                        ),
                    ],
                },
                {
                    group: '[slot] Eye',
                    id: 14,
                    holds: [
                        { name: 'Closed', id: 15, shapes: [shape(INK, capsule([132, 73], [140, 73], 1.2), 0)], hidden: true },
                        {
                            name: 'Open',
                            id: 16,
                            shapes: [shape(INK, circle([136, 71], 4), 0), shape(WHITE, circle([137.5, 69.5], 1.3), 0)],
                        },
                    ],
                },
                ...(repainted ? [berry] : []),
            ],
        },
    ];
}

mkdirSync(OUT, { recursive: true });
write('robin.psd', robin(false));
write('robin_repainted.psd', robin(true));
