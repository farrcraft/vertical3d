/**
 * Layered PSD and PSB files for make_image_fixtures.ts, written by hand from the format's
 * description, so a test does not compare the reader with a writer that shares its code.
 *
 * A sample's value is given by its layer's seed, its channel c, where 0 to 2 are the colours and 3
 * is the alpha, and its place in the layer:
 *
 * - 8 bits: (seed + 40x + 90y + 50c) mod 256 for a colour, and 255 - 60y for an alpha.
 * - 16 bits: 257 times the 8 bit value, and 3 more in a colour.
 * - 32 bits: the 8 bit value over 128, less 0.25 in a colour.
 *
 * A mask holds the values of the channel 0 of its own seed.
 *
 * A layer or a mask that is painted has the values its paint gives instead. A merged picture has
 * the bytes its paint gives, each made a sample as above.
 */

import { deflateSync } from 'node:zlib';

type Bits = 8 | 16 | 32;
type Compression = 'raw' | 'runs' | 'zip' | 'differences';

/** Top, left, bottom and right. */
export type Bounds = [number, number, number, number];

/** The byte of a channel at a pixel of the canvas. */
export type Paint = (channel: number, x: number, y: number) => number;

export interface MaskSettings {
    bounds: Bounds;
    outside: number;
    flags: number;
    seed: number;
    paint?: Paint;
    /** A painted mask kept apart from the one drawn with the path. */
    second?: { bounds: Bounds; outside: number; flags: number; seed: number };
    /** The densities and feathers, as their bytes. */
    softening?: number[];
}

export interface LayerSettings {
    /** The name in single bytes, and the whole name, which is left out when undefined. */
    short?: Buffer;
    name?: string;
    id?: number;
    bounds?: Bounds;
    seed?: number;
    paint?: Paint;
    compression?: Compression;
    /** Whether it has no alpha. */
    opaque?: boolean;
    hidden?: boolean;
    opacity?: number;
    fill?: number;
    blend?: string;
    clipped?: boolean;
    mask?: MaskSettings;
    tags?: Array<[string, Buffer]>;
    /** Each channel's data, instead of samples: a compression and what follows it. */
    data?: Buffer;
}

export interface FileSettings {
    bits?: Bits;
    grey?: boolean;
    wide?: boolean;
    size?: [number, number];
    /** The merged picture. It is black when left out. */
    merged?: Paint;
    /** Whether the merged picture has an alpha, its last channel. */
    alpha?: boolean;
    layers: LayerSettings[];
}

const EMPTY: Bounds = [0, 0, 0, 0];

function u16(...values: number[]): Buffer {
    const out = Buffer.alloc(values.length * 2);
    values.forEach((value, index) => out.writeUInt16BE(value & 0xffff, index * 2));
    return out;
}

function u32(...values: number[]): Buffer {
    const out = Buffer.alloc(values.length * 4);
    values.forEach((value, index) => out.writeUInt32BE(value >>> 0, index * 4));
    return out;
}

/** A length, which takes eight bytes in a PSB where it takes four in a PSD. */
function length(value: number, wide: boolean): Buffer {
    return wide ? u32(0, value) : u32(value);
}

/** The byte a layer without paint has at a place in it. */
function seeded(seed: number, channel: number, x: number, y: number): number {
    return channel === 3 ? 255 - 60 * y : (seed + 40 * x + 90 * y + 50 * channel) % 256;
}

/** A byte as one sample of a file. */
function sample(bits: Bits, channel: number, byte: number): Buffer {
    const alpha = channel === 3;
    if (bits === 8) {
        return Buffer.from([byte]);
    }
    if (bits === 16) {
        return u16(Math.min(byte * 257 + (alpha ? 0 : 3), 65535));
    }
    const out = Buffer.alloc(4);
    out.writeFloatBE(byte / 128 - (alpha ? 0 : 0.25));
    return out;
}

/** One row as runs. It starts with a byte that stands for nothing, when asked for. */
function runs(row: Buffer, idle: boolean): Buffer {
    const out: number[] = idle ? [128] : [];
    let at = 0;
    while (at < row.length) {
        let end = at + 1;
        while (end < row.length && end - at < 128 && row[end] === row[at]) {
            end += 1;
        }
        if (end - at > 2) {
            out.push(257 - (end - at), row.readUInt8(at));
            at = end;
            continue;
        }
        end = at + 1;
        while (end < row.length && end - at < 128 && !(row[end] === row[end + 1] && row[end] === row[end + 2])) {
            end += 1;
        }
        out.push(end - at - 1, ...row.subarray(at, end));
        at = end;
    }
    return Buffer.from(out);
}

/** One row as the difference of each sample from the one before. */
function differences(row: Buffer, bits: Bits): Buffer {
    const out = Buffer.alloc(row.length);
    if (bits === 16) {
        for (let at = 0; at < row.length; at += 2) {
            out.writeUInt16BE((row.readUInt16BE(at) - (at > 0 ? row.readUInt16BE(at - 2) : 0)) & 0xffff, at);
        }
        return out;
    }
    let bytes = row;
    if (bits === 32) {
        const width = row.length / 4;
        bytes = Buffer.from(row.map((_, at) => row.readUInt8((at % width) * 4 + Math.floor(at / width))));
    }
    bytes.forEach((byte, at) => out.writeUInt8((byte - (at > 0 ? bytes.readUInt8(at - 1) : 0)) & 0xff, at));
    return out;
}

/** A channel's compression and its samples. */
function channelData(
    file: FileSettings,
    { bounds, seed, paint }: { bounds: Bounds; seed: number; paint?: Paint | undefined },
    channel: number,
    compression: Compression,
): Buffer {
    const bits = file.bits ?? 8;
    const [top, left, bottom, right] = bounds;
    if (bottom <= top || right <= left) {
        return u16(0);
    }
    const rows = Array.from({ length: bottom - top }, (_row, y) =>
        Buffer.concat(
            Array.from({ length: right - left }, (_sample, x) =>
                sample(bits, channel, paint === undefined ? seeded(seed, channel, x, y) : paint(channel, left + x, top + y)),
            ),
        ),
    );
    switch (compression) {
        case 'raw':
            return Buffer.concat([u16(0), ...rows]);
        case 'runs': {
            // OpenImageIO takes the idle byte for a run, so only a file it is not given has one
            const packed = rows.map((row) => runs(row, file.grey === true));
            const lengths = packed.map((row) => (file.wide === true ? u32(row.length) : u16(row.length)));
            return Buffer.concat([u16(1), ...lengths, ...packed]);
        }
        case 'zip':
            return Buffer.concat([u16(2), deflateSync(Buffer.concat(rows))]);
        default:
            return Buffer.concat([u16(3), deflateSync(Buffer.concat(rows.map((row) => differences(row, bits))))]);
    }
}

function channels(file: FileSettings, layer: LayerSettings): Array<[number, Buffer]> {
    const bounds = layer.bounds ?? EMPTY;
    const colours = file.grey === true ? [0] : [0, 1, 2];
    const ids = layer.opaque === true ? colours : [-1, ...colours];
    const out: Array<[number, Buffer]> = ids.map((id) => [
        id,
        layer.data ?? channelData(file, { bounds, seed: layer.seed ?? 0, paint: layer.paint }, id < 0 ? 3 : id, layer.compression ?? 'raw'),
    ]);
    if (layer.mask !== undefined) {
        out.push([-2, channelData(file, layer.mask, 0, layer.compression ?? 'raw')]);
        if (layer.mask.second !== undefined) {
            out.push([-3, channelData(file, layer.mask.second, 0, 'raw')]);
        }
    }
    return out;
}

function maskSettings(mask: MaskSettings | undefined): Buffer {
    if (mask === undefined) {
        return u32(0);
    }
    const { second } = mask;
    const said = Buffer.concat([
        u32(...mask.bounds),
        Buffer.from([mask.outside, mask.flags]),
        ...(second === undefined ? [] : [Buffer.from([second.flags, second.outside]), u32(...second.bounds)]),
        Buffer.from(mask.softening ?? []),
    ]);
    const padded = Buffer.concat([said, Buffer.alloc((4 - (said.length % 4)) % 4)]);
    return Buffer.concat([u32(padded.length), padded]);
}

function tag(key: string, data: Buffer): Buffer {
    return Buffer.concat([Buffer.from(`8BIM${key}`), u32(data.length), data]);
}

function utf16(text: string): Buffer {
    return Buffer.concat([u32(text.length), Buffer.from(text, 'utf16le').swap16()]);
}

function record(file: FileSettings, layer: LayerSettings, held: Array<[number, Buffer]>): Buffer {
    const short = layer.short ?? Buffer.from((layer.name ?? '').replaceAll(/[^ -~]/g, '?'));
    const name = Buffer.concat([Buffer.from([short.length]), short]);
    const further = Buffer.concat([
        maskSettings(layer.mask),
        u32(8, 0xffff, 0xffff),
        name,
        Buffer.alloc((4 - (name.length % 4)) % 4),
        ...(layer.name === undefined ? [] : [tag('luni', utf16(layer.name))]),
        ...(layer.id === undefined ? [] : [tag('lyid', u32(layer.id))]),
        ...(layer.fill === undefined ? [] : [tag('iOpa', Buffer.from([layer.fill, 0, 0, 0]))]),
        ...(layer.tags ?? []).map(([key, data]) => tag(key, data)),
    ]);
    return Buffer.concat([
        u32(...(layer.bounds ?? EMPTY)),
        u16(held.length),
        ...held.map(([id, data]) => Buffer.concat([u16(id), length(data.length, file.wide === true)])),
        Buffer.from(`8BIM${layer.blend ?? 'norm'}`),
        Buffer.from([layer.opacity ?? 255, layer.clipped === true ? 1 : 0, layer.hidden === true ? 2 : 0, 0]),
        u32(further.length),
        further,
    ]);
}

/** The merged picture, channel after channel. */
function merged(file: FileSettings, planes: number): Buffer {
    const [width, height] = file.size ?? [8, 6];
    const { merged: paint } = file;
    if (paint === undefined) {
        return Buffer.alloc((width * height * planes * (file.bits ?? 8)) / 8);
    }
    return Buffer.concat(
        Array.from({ length: width * height * planes }, (_sample, at) => {
            const plane = Math.floor(at / (width * height));
            const channel = file.alpha === true && plane === planes - 1 ? 3 : plane;
            return sample(file.bits ?? 8, channel, paint(channel, at % width, Math.floor(at / width) % height));
        }),
    );
}

/** A whole file. */
export function psd(file: FileSettings): Buffer {
    const bits = file.bits ?? 8;
    const wide = file.wide === true;
    const [width, height] = file.size ?? [8, 6];
    const planes = (file.grey === true ? 1 : 3) + (file.alpha === true ? 1 : 0);
    const held = file.layers.map((layer) => channels(file, layer));
    const body = Buffer.concat([
        u16(file.alpha === true ? -file.layers.length : file.layers.length),
        ...file.layers.map((layer, index) => record(file, layer, held[index] ?? [])),
        ...held.flat().map(([, data]) => data),
    ]);
    const padded = Buffer.concat([body, Buffer.alloc((4 - (body.length % 4)) % 4)]);
    const deep = bits !== 8;
    // a file of 8 bits has its layers first, and any other in a block after the mask's settings
    const section = deep
        ? Buffer.concat([length(0, wide), u32(0), Buffer.from(`8BIMLr${bits}`), length(body.length, wide), padded])
        : Buffer.concat([length(padded.length, wide), padded, u32(0)]);
    return Buffer.concat([
        Buffer.from('8BPS'),
        u16(wide ? 2 : 1, 0, 0, 0, planes),
        u32(height, width),
        u16(bits, file.grey === true ? 1 : 3),
        u32(0, 0),
        length(section.length, wide),
        section,
        u16(0),
        merged(file, planes),
    ]);
}

/** The record above a group's layers, which says what the group is, and the one below them. */
export function groupStart(layer: LayerSettings, blend: string, closed = false): LayerSettings {
    return { ...layer, tags: [['lsct', Buffer.concat([u32(closed ? 2 : 1), Buffer.from(`8BIM${blend}`)])], ...(layer.tags ?? [])] };
}

export const GROUP_END: LayerSettings = { name: '</Layer group>', id: 99, tags: [['lsct', u32(3)]] };

/** The start of a layer's effects, as far as the setting that turns them on or off. */
function effects(on: boolean): Buffer {
    return Buffer.concat([u32(0, 16), Buffer.from('masterFXSwitchbool'), Buffer.from([on ? 1 : 0])]);
}

/** A figure in nested groups, with something of everything a record says. */
const FIGURE: LayerSettings[] = [
    { name: 'Background', id: 1, bounds: [0, 0, 6, 8], seed: 10, opaque: true },
    GROUP_END,
    { name: 'Arm', id: 2, bounds: [-1, -2, 3, 3], seed: 60, compression: 'runs', opacity: 102, fill: 128 },
    GROUP_END,
    { name: 'Œil 目 \u{1D11E}', id: 3, bounds: [2, 5, 5, 11], seed: 90, compression: 'zip', blend: 'scrn' },
    groupStart({ name: 'Head', id: 4, hidden: true }, 'mul ', true),
    groupStart({ name: 'Body', id: 5, opacity: 51, mask: { bounds: [1, 1, 3, 4], outside: 0, flags: 0, seed: 20 } }, 'pass'),
    {
        name: 'Shine',
        id: 6,
        bounds: [0, 0, 2, 2],
        seed: 5,
        clipped: true,
        blend: 'xxxx',
        tags: [
            ['lrFX', Buffer.alloc(8)],
            ['lfx2', effects(true)],
        ],
    },
    {
        name: 'Plain',
        id: 7,
        bounds: [0, 0, 2, 2],
        seed: 5,
        tags: [
            ['lrFX', Buffer.alloc(8)],
            ['lfx2', effects(false)],
        ],
    },
    { name: 'Old', id: 8, bounds: [0, 0, 2, 2], seed: 5, tags: [['lrFX', Buffer.alloc(8)]] },
    { name: 'Curves', id: 9, tags: [['curv', Buffer.alloc(4)]] },
    { name: 'Colour', id: 10, tags: [['SoCo', Buffer.alloc(4)]] },
    { name: 'Nothing', id: 11, blend: 'diff' },
    { short: Buffer.from([0x46, 0xf6, 0x6f]), bounds: [0, 0, 1, 1], seed: 1 },
    { short: Buffer.from('Fuß'), bounds: [0, 0, 1, 1], seed: 1 },
];

/** An artboard with a layer in it, and a plain group beside it. */
const ARTBOARDS: LayerSettings[] = [
    GROUP_END,
    { name: 'Drawing', id: 1, bounds: [0, 0, 2, 2], seed: 5 },
    // the version of the block, whose settings the reader does not read
    groupStart({ name: 'Artboard', id: 2, tags: [['artb', u32(16)]] }, 'pass'),
    GROUP_END,
    groupStart({ name: 'Group', id: 3 }, 'pass'),
];

/** The path that masks a layer, turned on or off. */
function path(on: boolean): [string, Buffer] {
    return ['vmsk', u32(3, on ? 0 : 4)];
}

const HALF_PAINTED = [1, 128];
const HALF_PATH = [4, 128];
const FEATHERED = [2, 0x40, 0, 0, 0, 0, 0, 0, 0];

const MASKED: LayerSettings[] = (() => {
    const at: LayerSettings = { bounds: [0, 0, 4, 4], seed: 30 };
    const bounds: Bounds = [1, -1, 3, 4];
    const painted: MaskSettings = { bounds, outside: 255, flags: 0, seed: 70 };
    const second = { bounds: [0, 0, 2, 2] as Bounds, outside: 0, flags: 2, seed: 140 };
    const both: MaskSettings = { bounds, outside: 0, flags: 8, seed: 70, second };
    const shape: Array<[string, Buffer]> = [['SoCo', Buffer.alloc(4)], path(true)];
    return [
        { ...at, name: 'painted', mask: painted },
        { ...at, name: 'disabled', mask: { ...painted, flags: 2 } },
        { ...at, name: 'half painted', mask: { ...painted, outside: 0, flags: 16, softening: HALF_PAINTED } },
        { ...at, name: 'half path', tags: [path(true)], mask: { ...painted, outside: 0, flags: 24, softening: HALF_PATH } },
        { ...at, name: 'feathered', mask: { ...painted, flags: 16, softening: FEATHERED } },
        { ...at, name: 'both', tags: [path(true)], mask: both },
        { ...at, name: 'both and half', tags: [path(true)], mask: { ...both, flags: 24, softening: HALF_PAINTED } },
        { ...at, name: 'shape', tags: shape, mask: { ...painted, flags: 8 } },
        { ...at, name: 'shape and painted', tags: shape, mask: { ...both, flags: 24, softening: HALF_PAINTED } },
        { ...at, name: 'path alone', tags: [path(true)] },
        { ...at, name: 'path off', tags: [path(false)] },
        {
            ...at,
            name: 'path and idle',
            tags: [path(true)],
            mask: { ...both, flags: 24, softening: HALF_PATH, second: { bounds: EMPTY, outside: 255, flags: 0, seed: 0 } },
        },
        { ...at, name: 'one value', mask: { bounds: EMPTY, outside: 0, flags: 0, seed: 0 } },
    ];
})();

/** A layer stored in each way, one above the other. */
function stored(): LayerSettings[] {
    const every: Compression[] = ['raw', 'runs', 'zip', 'differences'];
    return every.map((compression, index) => ({
        name: compression,
        id: index + 1,
        bounds: [index, -index, index + 4, 6 - index],
        seed: 17 * index,
        compression,
        mask: { bounds: [0, 0, 3, 2], outside: 255, flags: 0, seed: 11 },
    }));
}

/** A merged picture whose left half is opaque, and whose right half is clear and black. */
function picture(opaque: number): Paint {
    return (channel, x, y) => (x < 4 ? (channel === 3 ? opaque : 20 + 40 * x + 10 * y + 5 * channel) : 0);
}

const PICTURE = picture(255);

/** A group, whose records have no size, above a layer. */
const GROUPED: LayerSettings[] = [
    { name: 'Paint', id: 1, bounds: [0, 0, 6, 8], seed: 10 },
    GROUP_END,
    { name: 'Arm', id: 2, bounds: [-1, -2, 3, 3], seed: 60 },
    groupStart({ name: 'Body', id: 3 }, 'pass'),
];

/** One layer of a size its data cannot hold. */
function huge(data: Buffer, side = 300000): Buffer {
    return psd({ wide: true, layers: [{ name: 'huge', bounds: [0, 0, side, side], data }] });
}

/** One layer of 4 by 4 with the data given for each channel. */
function flawed(data: Buffer): Buffer {
    return psd({ layers: [{ name: 'flawed', bounds: [0, 0, 4, 4], data }] });
}

export function layeredFiles(): Record<string, Buffer> {
    return {
        'layers/figure.psd': psd({ layers: FIGURE }),
        'layers/figure.psb': psd({ wide: true, layers: FIGURE }),
        'layers/artboards.psd': psd({ layers: ARTBOARDS }),
        'layers/masks.psd': psd({ layers: MASKED }),
        'layers/masks16.psd': psd({ bits: 16, layers: MASKED }),
        'layers/masks32.psd': psd({ bits: 32, layers: MASKED }),
        'layers/rgb8.psd': psd({ layers: stored() }),
        'layers/rgb16.psd': psd({ bits: 16, layers: stored() }),
        'layers/rgb32.psd': psd({ bits: 32, layers: stored() }),
        'layers/rgb16.psb': psd({ bits: 16, wide: true, layers: stored() }),
        'layers/grey8.psd': psd({ grey: true, layers: stored() }),
        'layers/grey16.psd': psd({ bits: 16, grey: true, layers: stored() }),
        'layers/merged8.psd': psd({ layers: GROUPED, merged: PICTURE }),
        'layers/merged16.psb': psd({ bits: 16, wide: true, layers: GROUPED, merged: PICTURE }),
        'layers/merged_alpha8.psb': psd({ wide: true, alpha: true, layers: GROUPED, merged: PICTURE }),
        'layers/merged_alpha16.psd': psd({ bits: 16, alpha: true, layers: GROUPED, merged: PICTURE }),
        'layers/merged_alpha32.psb': psd({ bits: 32, wide: true, alpha: true, layers: GROUPED, merged: picture(128) }),
        'layers/merged_grey_alpha8.psd': psd({ grey: true, alpha: true, layers: GROUPED, merged: PICTURE }),
        'layers/merged_grey16.psd': psd({ bits: 16, grey: true, layers: GROUPED, merged: PICTURE }),
        'layers/huge_raw.psb': huge(Buffer.concat([u16(0), Buffer.alloc(16)])),
        'layers/huge_runs.psb': huge(Buffer.concat([u16(1), Buffer.alloc(16)])),
        'layers/huge_zip.psb': huge(Buffer.concat([u16(2), deflateSync(Buffer.alloc(4096))])),
        'layers/too_large.psb': huge(u16(0), 300001),
        'layers/zip_short.psd': flawed(Buffer.concat([u16(2), deflateSync(Buffer.alloc(15))])),
        'layers/zip_long.psd': flawed(Buffer.concat([u16(2), deflateSync(Buffer.alloc(17))])),
        'layers/runs_long.psd': flawed(Buffer.concat([u16(1), u16(2, 2, 2, 2), Buffer.from([252, 1, 253, 1, 253, 1, 253, 1])])),
        'layers/runs_short.psd': flawed(Buffer.concat([u16(1), u16(2, 2, 2, 2), Buffer.from([254, 1, 253, 1, 253, 1, 253, 1])])),
        'layers/unknown_compression.psd': flawed(Buffer.concat([u16(9), Buffer.alloc(16)])),
        'layers/group_without_end.psd': psd({ layers: [groupStart({ name: 'Open' }, 'norm')] }),
        'layers/group_without_start.psd': psd({ layers: [GROUP_END] }),
    };
}
