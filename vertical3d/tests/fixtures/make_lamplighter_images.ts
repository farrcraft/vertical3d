// Draw the images of the editor's lamplighter example into data/scripts/examples/lamplighter,
// where lamplighter.ts reads them.
//
// Each is a PNG of one part of a cut-out figure, or of what a second skin shows in its place. A
// part is drawn from flat shapes with a darker rim, in units of the figure around the joint it
// hangs from, at 200 pixels to a unit. The boxes here are the ones lamplighter.ts places its
// regions on.
//
// Run from the root of the tree:
//   node vertical3d/tests/fixtures/make_lamplighter_images.ts

import { mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { crc32, deflateSync } from 'node:zlib';

const OUT = join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'data', 'scripts', 'examples', 'lamplighter');
const PIXELS = 200;
/** Samples along each side of a pixel. */
const SAMPLES = 4;
/** How wide the dark rim of a shape is. */
const RIM = 0.022;

type Point = readonly [x: number, y: number];
type Color = readonly [red: number, green: number, blue: number];
/** The left, bottom, right and top of an image. */
type Box = readonly [left: number, bottom: number, right: number, top: number];
/** How far a point is outside a shape, below 0 inside it. */
type Distance = (at: Point) => number;

interface Shape {
    distance: Distance;
    color: Color;
    rim: number;
}

/** A color and its alpha at a point. */
type Paint = (at: Point) => { color: Color; alpha: number };

function circle(centre: Point, radius: number): Distance {
    return ([x, y]) => Math.hypot(x - centre[0], y - centre[1]) - radius;
}

/** A thick line with round ends. */
function capsule(from: Point, to: Point, radius: number): Distance {
    const along: Point = [to[0] - from[0], to[1] - from[1]];
    const length = along[0] ** 2 + along[1] ** 2;
    return ([x, y]) => {
        const share = Math.min(1, Math.max(0, ((x - from[0]) * along[0] + (y - from[1]) * along[1]) / length));
        return Math.hypot(x - from[0] - share * along[0], y - from[1] - share * along[1]) - radius;
    };
}

/** A polygon whose corners are rounded by growing it. */
function polygon(corners: readonly Point[], round = 0): Distance {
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

/** Where all of some shapes are. */
function within(...shapes: Distance[]): Distance {
    return (at) => Math.max(...shapes.map((each) => each(at)));
}

function shape(color: Color, distance: Distance, rim = RIM): Shape {
    return { distance, color, rim };
}

/** Shapes over each other, the last in front. Past them all is the color of the nearest, clear. */
function cutOut(...shapes: Shape[]): Paint {
    return (at) => {
        let color: Color = [0, 0, 0];
        let nearest = Infinity;
        for (const each of shapes) {
            const distance = each.distance(at);
            if (distance <= 0 || distance < nearest) {
                const shade = distance > -each.rim ? 0.55 : 1;
                color = [each.color[0] * shade, each.color[1] * shade, each.color[2] * shade];
                nearest = distance;
            }
        }
        return { color, alpha: nearest <= 0 ? 1 : 0 };
    };
}

/** A soft ellipse that is clear at its edge. */
function soft(color: Color, centre: Point, half: Point, strength: number): Paint {
    return ([x, y]) => {
        const out = Math.hypot((x - centre[0]) / half[0], (y - centre[1]) / half[1]);
        const inward = Math.max(0, 1 - out);
        return { color, alpha: strength * inward * inward * (3 - 2 * inward) };
    };
}

function chunk(kind: string, data: Buffer): Buffer {
    const body = Buffer.concat([Buffer.from(kind, 'ascii'), data]);
    const length = Buffer.alloc(4);
    length.writeUInt32BE(data.length);
    const check = Buffer.alloc(4);
    check.writeUInt32BE(crc32(body));
    return Buffer.concat([length, body, check]);
}

/** Draw a box of the figure's plane as an sRGB image with straight alpha. */
function draw(name: string, [left, bottom, right, top]: Box, paint: Paint): void {
    const width = Math.round((right - left) * PIXELS);
    const height = Math.round((top - bottom) * PIXELS);
    const rows = Buffer.alloc(height * (1 + width * 4));
    for (let row = 0; row < height; row++) {
        for (let column = 0; column < width; column++) {
            const solid = [0, 0, 0];
            const plain = [0, 0, 0];
            let alpha = 0;
            for (let sample = 0; sample < SAMPLES * SAMPLES; sample++) {
                const x = left + (column + ((sample % SAMPLES) + 0.5) / SAMPLES) / PIXELS;
                const y = top - (row + (Math.floor(sample / SAMPLES) + 0.5) / SAMPLES) / PIXELS;
                const found = paint([x, y]);
                found.color.forEach((channel, index) => {
                    solid[index] = (solid[index] ?? 0) + channel * found.alpha;
                    plain[index] = (plain[index] ?? 0) + channel;
                });
                alpha += found.alpha;
            }
            const at = row * (1 + width * 4) + 1 + column * 4;
            for (let index = 0; index < 3; index++) {
                const mean = alpha > 0 ? (solid[index] ?? 0) / alpha : (plain[index] ?? 0) / SAMPLES ** 2;
                rows[at + index] = Math.round(mean);
            }
            rows[at + 3] = Math.round((alpha / SAMPLES ** 2) * 255);
        }
    }
    const header = Buffer.alloc(13);
    header.writeUInt32BE(width, 0);
    header.writeUInt32BE(height, 4);
    header.set([8, 6, 0, 0, 0], 8); // eight bits of red, green, blue and alpha
    const signature = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
    const data = chunk('IDAT', deflateSync(rows, { level: 9 }));
    writeFileSync(join(OUT, name), Buffer.concat([signature, chunk('IHDR', header), data, chunk('IEND', Buffer.alloc(0))]));
}

const SKIN: Color = [236, 188, 150];
const HAIR: Color = [112, 66, 38];
const TEAL: Color = [38, 128, 132];
const PLUM: Color = [140, 48, 78];
const WOOL: Color = [240, 228, 204];
const BRASS: Color = [214, 164, 62];
const IRON: Color = [66, 70, 84];
const FLAME: Color = [255, 214, 120];
const TROUSERS: Color = [92, 78, 70];
const LEATHER: Color = [72, 46, 36];
const INK: Color = [40, 30, 34];

mkdirSync(OUT, { recursive: true });

/** The coat, from its collar down to its hem, with what trims it. */
function coat(name: string, cloth: Color, ...trims: Shape[]): void {
    const body = polygon(
        [
            [-0.24, 1.02],
            [0.2, 1.02],
            [0.34, 0.3],
            [0.5, -0.66],
            [-0.54, -0.66],
            [-0.32, 0.3],
        ],
        0.08,
    );
    const belt = shape(LEATHER, within(body, capsule([-0.7, 0.16], [0.7, 0.16], 0.055)));
    const buttons = [0.8, 0.52, -0.1, -0.38].map((height) => shape(BRASS, circle([0.17, height], 0.045), 0.012));
    draw(name, [-0.7, -0.8, 0.7, 1.2], cutOut(shape(cloth, body), belt, ...buttons, ...trims));
}
coat('coat.png', TEAL, shape(WOOL, capsule([-0.17, 1.08], [0.14, 1.08], 0.07)));
coat(
    'coat_winter.png',
    PLUM,
    ...[-0.5, -0.3, -0.1, 0.1, 0.3, 0.48].map((x) => shape(WOOL, circle([x, -0.66], 0.115), 0.012)),
    ...[-0.2, -0.04, 0.12].map((x) => shape(WOOL, circle([x, 1.06], 0.11), 0.012)),
);

/** The head, in profile toward +x, with what is worn on it. */
function head(name: string, ...worn: Shape[]): void {
    draw(
        name,
        [-0.5, -0.2, 0.6, 1.1],
        cutOut(
            shape(HAIR, circle([-0.05, 0.42], 0.36)),
            shape(SKIN, capsule([0, -0.08], [0.02, 0.1], 0.1)),
            shape(SKIN, circle([0.1, 0.34], 0.3)),
            shape(SKIN, circle([0.42, 0.3], 0.07)),
            shape(
                HAIR,
                polygon(
                    [
                        [-0.3, 0.55],
                        [0.32, 0.55],
                        [0.2, 0.68],
                        [-0.2, 0.7],
                    ],
                    0.05,
                ),
            ),
            shape(INK, circle([0.22, 0.38], 0.032), 0),
            shape(INK, capsule([0.2, 0.17], [0.29, 0.19], 0.012), 0),
            ...worn,
        ),
    );
}
head('head.png');
head(
    'head_winter.png',
    shape(
        PLUM,
        polygon(
            [
                [-0.32, 0.6],
                [0.32, 0.6],
                [0.18, 0.86],
                [-0.24, 0.88],
            ],
            0.06,
        ),
    ),
    shape(WOOL, capsule([-0.36, 0.58], [0.34, 0.56], 0.075)),
    shape(WOOL, circle([-0.06, 0.96], 0.1)),
    shape(BRASS, capsule([-0.2, 0], [0.22, -0.02], 0.09)),
);

/** The sleeve of the near arm, held out along +x, from the shoulder to the cuff. */
function sleeve(name: string, cloth: Color, cuff: Color): void {
    const cloths = shape(
        cloth,
        polygon(
            [
                [-0.06, 0.1],
                [0.6, 0.075],
                [1.08, 0.09],
                [1.08, -0.09],
                [0.6, -0.085],
                [-0.06, -0.1],
            ],
            0.06,
        ),
    );
    draw(name, [-0.2, -0.25, 1.3, 0.25], cutOut(cloths, shape(cuff, capsule([1.1, 0.11], [1.1, -0.11], 0.065))));
}
sleeve('sleeve.png', TEAL, WOOL);
sleeve('sleeve_winter.png', PLUM, WOOL);

draw('hand.png', [-0.15, -0.15, 0.15, 0.15], cutOut(shape(SKIN, circle([0, 0], 0.12))));
draw(
    'arm_back.png',
    [-0.25, -1.3, 0.25, 0.2],
    cutOut(
        shape(SKIN, circle([0.02, -1.13], 0.11)),
        shape([28, 98, 104], capsule([0, 0], [0, -0.95], 0.14)),
        shape(WOOL, capsule([-0.1, -0.98], [0.1, -0.98], 0.06)),
    ),
);
draw(
    'leg.png',
    [-0.25, -1.4, 0.45, 0.2],
    cutOut(
        shape(TROUSERS, capsule([0, 0], [0, -0.95], 0.16)),
        shape(
            LEATHER,
            polygon(
                [
                    [-0.12, -0.85],
                    [0.12, -0.85],
                    [0.12, -1.1],
                    [0.32, -1.2],
                    [0.32, -1.32],
                    [-0.12, -1.32],
                ],
                0.05,
            ),
        ),
    ),
);
draw(
    'lantern.png',
    [-0.3, -1, 0.3, 0.1],
    cutOut(
        shape(
            IRON,
            within(circle([0, -0.12], 0.13), (at) => -circle([0, -0.12], 0.09)(at)),
            0,
        ),
        shape(
            FLAME,
            polygon(
                [
                    [-0.17, -0.42],
                    [0.17, -0.42],
                    [0.14, -0.8],
                    [-0.14, -0.8],
                ],
                0.03,
            ),
        ),
        shape(
            [255, 250, 226],
            polygon(
                [
                    [0, -0.48],
                    [0.07, -0.66],
                    [0, -0.74],
                    [-0.07, -0.66],
                ],
                0.02,
            ),
            0,
        ),
        shape(
            IRON,
            polygon(
                [
                    [-0.2, -0.38],
                    [0.2, -0.38],
                    [0.06, -0.24],
                    [-0.06, -0.24],
                ],
                0.025,
            ),
        ),
        shape(IRON, capsule([-0.18, -0.86], [0.18, -0.86], 0.05)),
    ),
);
draw('glow.png', [-1.2, -1.2, 1.2, 1.2], soft([255, 168, 70], [0, 0], [1.2, 1.2], 0.8));
draw('shade.png', [-1.2, -0.25, 1.2, 0.25], soft([44, 40, 84], [0, 0], [1.2, 0.25], 0.95));
draw('mist.png', [-1.8, -0.4, 1.8, 0.4], soft([96, 128, 176], [0, 0], [1.8, 0.4], 0.9));
