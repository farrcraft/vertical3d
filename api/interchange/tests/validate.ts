/**
 * Check every glTF file a suite wrote against the Khronos glTF validator. A file passes with no
 * error and no warning. The validator's notes, such as one on an extension outside its checks,
 * are printed and pass.
 *
 * ctest runs it after the suite that writes the files, from beside the suite's executable.
 *
 * Usage: node api/interchange/tests/validate.ts <directory>
 */

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import * as path from 'node:path';

import validator from 'gltf-validator';

/** The validator's severities, as numbers. */
const ERROR = 0;
const WARNING = 1;

async function main(): Promise<number> {
    const directory = process.argv[2];
    if (directory === undefined || !existsSync(directory)) {
        console.error('usage: node api/interchange/tests/validate.ts <directory>, which must hold the files a suite wrote');
        return 2;
    }
    const files = readdirSync(directory).filter((name) => /\.(glb|gltf)$/i.test(name));
    if (files.length === 0) {
        console.error(`${directory} holds no .glb or .gltf file to check`);
        return 1;
    }
    const checked = await Promise.all(
        files.toSorted().map(async (name) => ({
            name,
            report: await validator.validateBytes(new Uint8Array(readFileSync(path.join(directory, name))), {
                uri: name,
                // a .gltf names its buffer by a relative URI
                externalResourceFunction: async (uri) => new Uint8Array(readFileSync(path.join(directory, decodeURIComponent(uri)))),
            }),
        })),
    );
    let failed = 0;
    for (const { name, report } of checked) {
        const { numErrors, numWarnings, messages } = report.issues;
        const passed = numErrors === 0 && numWarnings === 0;
        console.log(`${passed ? 'ok' : 'FAILED'} ${name}: ${numErrors} errors, ${numWarnings} warnings`);
        for (const message of messages) {
            const kind = message.severity === ERROR ? 'error' : message.severity === WARNING ? 'warning' : 'note';
            console.log(`    ${kind} ${message.code} ${message.pointer ?? ''} ${message.message}`);
        }
        if (!passed) {
            failed++;
        }
    }
    return failed === 0 ? 0 : 1;
}

process.exitCode = await main();
