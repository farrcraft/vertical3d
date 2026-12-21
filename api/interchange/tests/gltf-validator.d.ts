/**
 * The part of the Khronos glTF validator's npm package that validate.ts uses. The package ships
 * no declarations of its own.
 */
declare module 'gltf-validator' {
    interface Message {
        code: string;
        message: string;
        /** 0 an error, 1 a warning, 2 a note and 3 a hint */
        severity: number;
        pointer?: string;
    }

    interface Report {
        issues: {
            numErrors: number;
            numWarnings: number;
            messages: Message[];
        };
    }

    interface Options {
        uri?: string;
        externalResourceFunction?: (uri: string) => Promise<Uint8Array>;
    }

    const validator: {
        validateBytes(data: Uint8Array, options?: Options): Promise<Report>;
    };
    export default validator;
}
