/**
 * A painted file for make_image_fixtures.ts, whose merged picture is what its layers show. A test
 * can hold a figure made from the layers to it.
 *
 * The merged picture is worked out here from the layers, on the values the file stores, as a paint
 * program blends them. The colours are chosen so that a renderer that blends linear light instead
 * shows nearly the same:
 *
 * - A layer that multiplies or screens is black and white, which its working space does not change.
 * - A layer that adds lies on black.
 * - A layer that is part clear is close to the colours behind it.
 */

import { type Bounds, GROUP_END, groupStart, type LayerSettings, type MaskSettings, psd } from './psd_layers.ts';

const SIZE = 48;

type Color = readonly [red: number, green: number, blue: number];
type Test = (x: number, y: number) => boolean;

/** A layer that shows in the merged picture, with all that its groups do to it. */
interface Shown {
    bounds: Bounds;
    color: (x: number, y: number) => Color;
    /** Where it has paint that no mask hides, which is everywhere when left out. */
    there?: Test;
    opacity?: number;
    blend?: (behind: number, own: number) => number;
}

const everywhere: Test = () => true;

/** The light half, the dark half and a black strip below them. */
const BACKGROUND: Shown = {
    bounds: [0, 0, SIZE, SIZE],
    color: (x, y) => (y >= 40 ? [0, 0, 0] : x < 24 ? [200, 120, 60] : [60, 110, 190]),
};

/** It starts to the left of the canvas, in a group that is half clear. */
const TORSO: Shown = { bounds: [8, -6, 24, 18], color: () => [230, 140, 80], opacity: (128 / 255) * (204 / 255) };

const SHADE: Shown = {
    bounds: [4, 20, 20, 36],
    color: (_x, y) => (y < 28 ? [255, 255, 255] : [0, 0, 0]),
    blend: (behind, own) => (behind * own) / 255,
};

const GLOW: Shown = {
    bounds: [28, 4, 38, 30],
    color: (_x, y) => (y < 16 ? [0, 0, 0] : [255, 255, 255]),
    blend: (behind, own) => behind + own - (behind * own) / 255,
};

/** It ends below the canvas. */
const SPARK: Shown = { bounds: [41, 30, 50, 46], color: () => [90, 40, 10], blend: (behind, own) => Math.min(255, behind + own) };

/** It has a clear corner. Its mask hides its left, and that of its group its bottom. */
const ARM_PAINT: Test = (x, y) => x < 40 || y >= 20;
const ARM: Shown = {
    bounds: [12, 28, 34, 44],
    color: () => [240, 240, 40],
    there: (x, y) => ARM_PAINT(x, y) && x >= 32 && y < 30,
};

const SHOWN = [BACKGROUND, TORSO, SHADE, GLOW, SPARK, ARM];

function mergedAt(channel: number, x: number, y: number): number {
    let value = 0;
    for (const each of SHOWN) {
        const [top, left, bottom, right] = each.bounds;
        if (x < left || x >= right || y < top || y >= bottom || !(each.there ?? everywhere)(x, y)) {
            continue;
        }
        const own = each.color(x, y)[channel] ?? 0;
        const blended = each.blend === undefined ? own : each.blend(value, own);
        value += (blended - value) * (each.opacity ?? 1);
    }
    return Math.round(value);
}

/** The bounds of a layer and its paint, clear where a test says so. */
function painted(name: string, id: number, { bounds, color }: Shown, paint: Test = everywhere): LayerSettings {
    return {
        name,
        id,
        bounds,
        compression: 'runs',
        paint: (channel, x, y) => (channel === 3 ? (paint(x, y) ? 255 : 0) : (color(x, y)[channel] ?? 0)),
    };
}

/** A mask that hides a rectangle. */
function hiding(bounds: Bounds): MaskSettings {
    return { bounds, outside: 255, flags: 0, seed: 0, paint: () => 0 };
}

const WHOLE: Shown = { bounds: [0, 0, SIZE, SIZE], color: () => [255, 0, 255] };

export function paintedFile(): Buffer {
    const layers: LayerSettings[] = [
        { ...painted('Background', 1, BACKGROUND), opaque: true },
        GROUP_END,
        { ...painted('Torso', 2, TORSO), opacity: 204 },
        groupStart({ name: 'Body', id: 3, opacity: 128 }, 'pass'),
        { ...painted('Shade', 4, SHADE), blend: 'mul ' },
        { ...painted('Glow', 5, GLOW), blend: 'scrn' },
        { ...painted('Spark', 6, SPARK), blend: 'lddg' },
        GROUP_END,
        { ...painted('Arm', 7, ARM, ARM_PAINT), mask: hiding([12, 28, 34, 32]) },
        groupStart({ name: 'Right', id: 8, mask: hiding([30, 0, 48, 48]) }, 'pass'),
        { ...painted('Hat', 9, WHOLE), hidden: true },
        GROUP_END,
        painted('Mouth', 10, WHOLE),
        groupStart({ name: 'Faces', id: 11, hidden: true }, 'pass'),
    ];
    return psd({ size: [SIZE, SIZE], layers, merged: mergedAt });
}
