/**
 * Write a macOS icon, an .icns file, from the .ico appicon draws an app's SVG into.
 *
 * An .ico holds an image for each size Windows shows, the largest as a 256-pixel PNG. An .icns
 * holds PNG images too, each under a type that says its size. The 256-pixel image is written
 * under two: 256 points on an ordinary display, and 128 points on a Retina one. macOS scales
 * them to every other size.
 *
 * The build runs it as it draws the icon of each app bundle.
 *
 * Usage: node scripts/icns.ts <ico> <icns>
 *
 * The exit status is 2 when the .ico holds no 256-pixel PNG or an argument is missing, and 0
 * otherwise.
 */

import { readFileSync, writeFileSync } from 'node:fs';

import { UsageError, options, runGate } from './lib/cli.ts';
import { GateError } from './lib/git.ts';

const USAGE = 'usage: node scripts/icns.ts <ico> <icns>';

/** The first bytes of every PNG file. */
const PNG = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);

/** The .icns types of a 256-pixel image: 256 points at one pixel each, and 128 points at two. */
const TYPES = ['ic08', 'ic13'] as const;

/** The 256-pixel PNG an .ico holds, or null when it holds none. */
export function largestImage(ico: Buffer): Buffer | null {
    // a header of 6 bytes, whose second and third numbers are 1 for an icon and the image count
    if (ico.length < 6 || ico.readUInt16LE(2) !== 1) {
        return null;
    }
    for (let index = 0; index < ico.readUInt16LE(4); index++) {
        const entry = 6 + index * 16;
        if (entry + 16 > ico.length) {
            return null;
        }
        // a width and a height of 0 stand for 256
        if (ico.readUInt8(entry) !== 0 || ico.readUInt8(entry + 1) !== 0) {
            continue;
        }
        const offset = ico.readUInt32LE(entry + 12);
        const image = ico.subarray(offset, offset + ico.readUInt32LE(entry + 8));
        if (image.subarray(0, PNG.length).equals(PNG)) {
            return image;
        }
    }
    return null;
}

/** An .icns file that holds a 256-pixel PNG. Its lengths are big-endian, and count their header. */
export function icns(png: Buffer): Buffer {
    const block = (type: string, body: Buffer) => {
        const header = Buffer.alloc(8);
        header.write(type, 'latin1');
        header.writeUInt32BE(header.length + body.length, 4);
        return Buffer.concat([header, body]);
    };
    return block('icns', Buffer.concat(TYPES.map((type) => block(type, png))));
}

function main(): number {
    const { positionals } = options(USAGE, {}, true);
    const [from, to] = positionals;
    if (from === undefined || to === undefined || positionals.length !== 2) {
        throw new UsageError(USAGE);
    }
    const png = largestImage(readFileSync(from));
    if (png === null) {
        throw new GateError(`${from} is not an .ico that holds a 256-pixel PNG`);
    }
    writeFileSync(to, icns(png));
    return 0;
}

runGate(import.meta.url, main);
