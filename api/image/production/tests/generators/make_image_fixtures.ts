/**
 * Write the fixtures of the production image library: an image of each format and depth it reads,
 * written by hand rather than through OpenImageIO, so a test compares two readings of a format.
 *
 * Every image is 3 texels across and 2 down, from the top left. Its values are one of three sets,
 * by the depth, where x and y are the texel's place:
 *
 * - 8 bits: red is 10 + 40x, green is 20 + 90y, blue is 7, and alpha is 255 - 64x.
 * - 16 bits: 257 times the 8 bit value, and 3 more in red, green and blue.
 * - half and float: red is 0.5x - 0.25, green is 4y, blue is 0.125, and alpha is 1 - 0.25x.
 *
 * A grey image holds the red. An image named premultiplied holds the same values, marked so. The
 * hdr holds 0.5 + 0.5x, 4y and 0.125, since its format has no negative value.
 *
 * The files under data/layers/ are layered, and psd_layers.ts makes them.
 *
 * Usage: node api/image/production/tests/generators/make_image_fixtures.ts
 */

import { mkdirSync, writeFileSync } from 'node:fs';
import * as path from 'node:path';
import { crc32, deflateSync } from 'node:zlib';

import { layeredFiles } from './psd_layers.ts';
import { paintedFile, repaintedFile, taggedFile } from './psd_painted.ts';

const WIDTH = 3;
const HEIGHT = 2;

type Depth = 'byte' | 'word' | 'half' | 'float';

/** One channel's name: red, green, blue or alpha. */
type Channel = 'R' | 'G' | 'B' | 'A';

const RGB: Channel[] = ['R', 'G', 'B'];
const RGBA: Channel[] = ['R', 'G', 'B', 'A'];

/** The value of a channel at a texel. */
function valueOf(depth: Depth, channel: Channel, x: number, y: number): number {
    if (depth === 'half' || depth === 'float') {
        return { R: 0.5 * x - 0.25, G: 4 * y, B: 0.125, A: 1 - 0.25 * x }[channel];
    }
    const byte = { R: 10 + 40 * x, G: 20 + 90 * y, B: 7, A: 255 - 64 * x }[channel];
    if (depth === 'byte') {
        return byte;
    }
    return byte * 257 + (channel === 'A' ? 0 : 3);
}

/** The bits of a half that holds a value exactly. Every value here is zero or a normal half. */
function halfBits(value: number): number {
    if (value === 0) {
        return 0;
    }
    const sign = value < 0 ? 0x8000 : 0;
    const exponent = Math.floor(Math.log2(Math.abs(value)));
    const fraction = Math.abs(value) / 2 ** exponent - 1;
    return sign | ((exponent + 15) << 10) | Math.round(fraction * 1024);
}

/** One value's bytes at a depth. */
function encoded(depth: Depth, value: number, bigEndian: boolean): Buffer {
    if (depth === 'byte') {
        return Buffer.from([value]);
    }
    if (depth === 'float') {
        const out = Buffer.alloc(4);
        out.writeFloatLE(value);
        return out;
    }
    const bits = depth === 'half' ? halfBits(value) : value;
    const out = Buffer.alloc(2);
    if (bigEndian) {
        out.writeUInt16BE(bits);
    } else {
        out.writeUInt16LE(bits);
    }
    return out;
}

/** Every texel's place, row by row from the top. */
function places(): Array<[number, number]> {
    const out: Array<[number, number]> = [];
    for (let y = 0; y < HEIGHT; ++y) {
        for (let x = 0; x < WIDTH; ++x) {
            out.push([x, y]);
        }
    }
    return out;
}

/** The texels, each one's channels together. */
function interleaved(depth: Depth, channels: Channel[], bigEndian = false): Buffer {
    return Buffer.concat(places().flatMap(([x, y]) => channels.map((channel) => encoded(depth, valueOf(depth, channel, x, y), bigEndian))));
}

function u16(...values: number[]): Buffer {
    const out = Buffer.alloc(values.length * 2);
    values.forEach((value, index) => out.writeUInt16LE(value, index * 2));
    return out;
}

function u32(...values: number[]): Buffer {
    const out = Buffer.alloc(values.length * 4);
    values.forEach((value, index) => out.writeUInt32LE(value, index * 4));
    return out;
}

function u16be(...values: number[]): Buffer {
    return u16(...values).swap16();
}

function u32be(...values: number[]): Buffer {
    return u32(...values).swap32();
}

// TIFF: a header, the texels, the values too wide for a directory's entry, and the directories

interface TiffOptions {
    /** 1 for an alpha the colour is multiplied by, 2 for one it is not. */
    alpha?: 1 | 2;
    /** Whether an Exif directory says the image is sRGB. */
    srgb?: boolean;
}

/** One entry of a directory, its values shorts or longs. */
interface Entry {
    tag: number;
    type: 'short' | 'long';
    values: number[];
}

/** A directory at an offset, with the values its entries do not hold after it. */
function directory(entries: Entry[], offset: number): Buffer {
    const sorted = entries.toSorted((left, right) => left.tag - right.tag);
    let after = offset + 2 + sorted.length * 12 + 4;
    const rows: Buffer[] = [];
    const wide: Buffer[] = [];
    for (const entry of sorted) {
        const values = entry.type === 'short' ? u16(...entry.values) : u32(...entry.values);
        let held: Buffer = Buffer.concat([values, Buffer.alloc(4)]).subarray(0, 4);
        if (values.length > 4) {
            held = u32(after);
            wide.push(values);
            after += values.length;
        }
        rows.push(Buffer.concat([u16(entry.tag, entry.type === 'short' ? 3 : 4), u32(entry.values.length), held]));
    }
    return Buffer.concat([u16(sorted.length), ...rows, u32(0), ...wide]);
}

function tiff(depth: Depth, channels: Channel[], options: TiffOptions = {}): Buffer {
    const texels = interleaved(depth, channels);
    const bits = { byte: 8, word: 16, half: 16, float: 32 }[depth];
    const colours = channels.filter((channel) => channel !== 'A').length;
    const start = 8;
    const exif = start + texels.length + (texels.length % 2);
    const exifDirectory = options.srgb ? directory([{ tag: 40961, type: 'short', values: [1] }], exif) : Buffer.alloc(0);
    const first = exif + exifDirectory.length;
    const entries: Entry[] = [
        { tag: 256, type: 'short', values: [WIDTH] },
        { tag: 257, type: 'short', values: [HEIGHT] },
        { tag: 258, type: 'short', values: channels.map(() => bits) },
        { tag: 259, type: 'short', values: [1] },
        { tag: 262, type: 'short', values: [colours === 3 ? 2 : 1] },
        { tag: 273, type: 'long', values: [start] },
        { tag: 277, type: 'short', values: [channels.length] },
        { tag: 278, type: 'short', values: [HEIGHT] },
        { tag: 279, type: 'long', values: [texels.length] },
        { tag: 284, type: 'short', values: [1] },
        { tag: 339, type: 'short', values: channels.map(() => (depth === 'half' || depth === 'float' ? 3 : 1)) },
    ];
    if (options.alpha !== undefined) {
        entries.push({ tag: 338, type: 'short', values: [options.alpha] });
    }
    if (options.srgb) {
        entries.push({ tag: 34665, type: 'long', values: [exif] });
    }
    return Buffer.concat([
        Buffer.from('II'),
        u16(42),
        u32(first),
        texels,
        Buffer.alloc(texels.length % 2),
        exifDirectory,
        directory(entries, first),
    ]);
}

// OpenEXR: scanlines with no compression, each line's channels one after another by name

/** A channel of an EXR file: its name, its depth, and the value it holds. */
interface ExrChannel {
    name: string;
    depth: 'half' | 'float';
    channel: Channel;
}

function text(value: string): Buffer {
    return Buffer.from(`${value}\0`);
}

function attribute(name: string, type: string, value: Buffer): Buffer {
    return Buffer.concat([text(name), text(type), u32(value.length), value]);
}

function floats(...values: number[]): Buffer {
    return Buffer.concat(values.map((value) => encoded('float', value, false)));
}

function exr(channels: ExrChannel[], attributes: Buffer[] = []): Buffer {
    const sorted = channels.toSorted((left, right) => (left.name < right.name ? -1 : 1));
    const list = sorted.map((channel) => Buffer.concat([text(channel.name), u32(channel.depth === 'half' ? 1 : 2), u32(0), u32(1, 1)]));
    const window = u32(0, 0, WIDTH - 1, HEIGHT - 1);
    const header = Buffer.concat([
        u32(20000630, 2),
        attribute('channels', 'chlist', Buffer.concat([...list, Buffer.alloc(1)])),
        attribute('compression', 'compression', Buffer.from([0])),
        attribute('dataWindow', 'box2i', window),
        attribute('displayWindow', 'box2i', window),
        attribute('lineOrder', 'lineOrder', Buffer.from([0])),
        attribute('pixelAspectRatio', 'float', floats(1)),
        attribute('screenWindowCenter', 'v2f', floats(0, 0)),
        attribute('screenWindowWidth', 'float', floats(1)),
        ...attributes,
        Buffer.alloc(1),
    ]);
    const lines: Buffer[] = [];
    for (let y = 0; y < HEIGHT; ++y) {
        const values: Buffer[] = [];
        for (const channel of sorted) {
            for (let x = 0; x < WIDTH; ++x) {
                values.push(encoded(channel.depth, valueOf(channel.depth, channel.channel, x, y), false));
            }
        }
        const line = Buffer.concat(values);
        lines.push(Buffer.concat([u32(y, line.length), line]));
    }
    const offsets = Buffer.alloc(HEIGHT * 8);
    let at = header.length + offsets.length;
    lines.forEach((line, index) => {
        offsets.writeBigUInt64LE(BigInt(at), index * 8);
        at += line.length;
    });
    return Buffer.concat([header, offsets, ...lines]);
}

function exrChannels(depth: 'half' | 'float', channels: Channel[]): ExrChannel[] {
    return channels.map((channel) => ({ name: channel, depth, channel }));
}

// The other formats

/** A Radiance file. An image narrower than 8 texels has its lines written whole. */
function hdr(): Buffer {
    const header = Buffer.from(`#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y ${HEIGHT} +X ${WIDTH}\n`);
    const texels = places().map(([x, y]) => {
        const colour = [0.5 + 0.5 * x, 4 * y, 0.125];
        const exponent = Math.floor(Math.log2(Math.max(...colour))) + 1;
        return Buffer.from([...colour.map((value) => (value / 2 ** exponent) * 256), exponent + 128]);
    });
    return Buffer.concat([header, ...texels]);
}

/** A Photoshop file with no layers: its merged image alone, each channel whole after the last. */
function psd(depth: 'byte' | 'word', channels: Channel[]): Buffer {
    const planes = channels.flatMap((channel) => places().map(([x, y]) => encoded(depth, valueOf(depth, channel, x, y), true)));
    return Buffer.concat([
        Buffer.from('8BPS'),
        u16be(1, 0, 0, 0, channels.length),
        u32be(HEIGHT, WIDTH),
        u16be(depth === 'byte' ? 8 : 16, channels.length === 1 ? 1 : 3),
        u32be(0, 0, 0),
        u16be(0),
        ...planes,
    ]);
}

/** A DirectDraw surface of 32 bit texels, blue first and alpha last. */
function dds(): Buffer {
    const header = u32(
        124,
        0x100f,
        HEIGHT,
        WIDTH,
        WIDTH * 4,
        0,
        0,
        ...Array.from({ length: 11 }, () => 0),
        32,
        0x41,
        0,
        32,
        0xff0000,
        0xff00,
        0xff,
        0xff000000,
        0x1000,
        0,
        0,
        0,
        0,
    );
    return Buffer.concat([Buffer.from('DDS '), header, interleaved('byte', ['B', 'G', 'R', 'A'])]);
}

/** A Truevision file from the top line down. Its footer's extension says what the alpha is. */
function tga(channels: Channel[], alphaType = 0): Buffer {
    const bits = channels.length * 8;
    const descriptor = 0x20 | (channels.includes('A') ? 8 : 0);
    const header = Buffer.concat([
        Buffer.from([0, 0, channels.length < 3 ? 3 : 2, 0, 0, 0, 0, 0]),
        u16(0, 0, WIDTH, HEIGHT),
        Buffer.from([bits, descriptor]),
    ]);
    const texels = interleaved('byte', channels);
    if (alphaType === 0) {
        return Buffer.concat([header, texels]);
    }
    const extension = Buffer.alloc(495);
    extension.writeUInt16LE(495, 0);
    extension.writeUInt8(alphaType, 494);
    return Buffer.concat([header, texels, extension, u32(header.length + texels.length, 0), Buffer.from('TRUEVISION-XFILE.\0')]);
}

function chunk(type: string, data: Buffer): Buffer {
    const body = Buffer.concat([Buffer.from(type), data]);
    return Buffer.concat([u32be(data.length), body, u32be(crc32(body))]);
}

/** A PNG of a depth, with chunks between its header and its texels that name its space. */
function png(depth: 'byte' | 'word', channels: Channel[], spaces: Buffer[] = []): Buffer {
    const colourType = channels.length === 1 ? 0 : channels.length === 2 ? 4 : channels.length === 3 ? 2 : 6;
    const texels = interleaved(depth, channels, true);
    const line = texels.length / HEIGHT;
    const lines = Array.from({ length: HEIGHT }, (_, y) => Buffer.concat([Buffer.alloc(1), texels.subarray(y * line, (y + 1) * line)]));
    return Buffer.concat([
        Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
        chunk('IHDR', Buffer.concat([u32be(WIDTH, HEIGHT), Buffer.from([depth === 'byte' ? 8 : 16, colourType, 0, 0, 0])])),
        ...spaces,
        chunk('IDAT', deflateSync(Buffer.concat(lines))),
        chunk('IEND', Buffer.alloc(0)),
    ]);
}

/** The chromaticities of ACEScg, whose white is the ACES white, and of a space with no ID. */
const ACESCG = [0.713, 0.293, 0.165, 0.83, 0.128, 0.044, 0.32168, 0.33767];
const UNNAMED = [0.7, 0.25, 0.2, 0.7, 0.1, 0.05, 0.3127, 0.329];

const layers: ExrChannel[] = [
    ...exrChannels('half', RGB),
    { name: 'albedo.R', depth: 'half', channel: 'G' },
    { name: 'albedo.G', depth: 'half', channel: 'G' },
    { name: 'albedo.B', depth: 'half', channel: 'G' },
    { name: 'Z', depth: 'float', channel: 'A' },
];

const files: Record<string, Buffer> = {
    'rgb8_srgb.tif': tiff('byte', RGB, { srgb: true }),
    'grey8.tif': tiff('byte', ['R']),
    'grey_alpha8.tif': tiff('byte', ['R', 'A'], { alpha: 2 }),
    'rgba8_premultiplied.tif': tiff('byte', RGBA, { alpha: 1 }),
    'rgba16.tif': tiff('word', RGBA, { alpha: 2 }),
    'rgb_half.tif': tiff('half', RGB),
    'grey_float.tif': tiff('float', ['R']),
    'rgba_half.exr': exr(exrChannels('half', RGBA)),
    'rgb_float_acescg.exr': exr(exrChannels('float', RGB), [attribute('chromaticities', 'chromaticities', floats(...ACESCG))]),
    'rgb_half_unnamed.exr': exr(exrChannels('half', RGB), [attribute('chromaticities', 'chromaticities', floats(...UNNAMED))]),
    'rgb_half_srgb.exr': exr(exrChannels('half', RGB), [attribute('colorInteropID', 'string', Buffer.from('srgb_rec709_scene'))]),
    'rgb_half_data.exr': exr(exrChannels('half', RGB), [attribute('colorInteropID', 'string', Buffer.from('data'))]),
    'grey_half.exr': exr([{ name: 'Y', depth: 'half', channel: 'R' }]),
    'layers.exr': exr(layers),
    'depth.exr': exr([{ name: 'Z', depth: 'float', channel: 'R' }]),
    'rgb.hdr': hdr(),
    'rgb8.psd': psd('byte', RGB),
    'rgb16.psd': psd('word', RGB),
    'grey8.psd': psd('byte', ['R']),
    'rgba8.dds': dds(),
    'grey8.tga': tga(['R']),
    'grey_alpha8.tga': tga(['R', 'A']),
    'rgba8.tga': tga(['B', 'G', 'R', 'A']),
    'rgba8_premultiplied.tga': tga(['B', 'G', 'R', 'A'], 4),
    'grey_alpha8.png': png('byte', ['R', 'A']),
    'rgb8_gamma22.png': png('byte', RGB, [chunk('gAMA', u32be(45455))]),
    'rgb16_linear.png': png('word', RGB, [chunk('gAMA', u32be(100000))]),
    'rgb16_rec2100_pq.png': png('word', RGB, [chunk('cICP', Buffer.from([9, 16, 0, 1]))]),
    ...layeredFiles(),
    'layers/painted.psd': paintedFile(),
    'layers/repainted.psd': repaintedFile(),
    'layers/tagged.psd': taggedFile(),
};

const data = path.join(import.meta.dirname, '..', 'data');
mkdirSync(path.join(data, 'layers'), { recursive: true });
for (const [name, bytes] of Object.entries(files)) {
    writeFileSync(path.join(data, name), bytes);
}
