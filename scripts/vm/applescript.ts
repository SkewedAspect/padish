//----------------------------------------------------------------------------------------------------------------------
// AppleScript values
//----------------------------------------------------------------------------------------------------------------------

export class AsEnum
{
    readonly name : string;

    constructor(name : string)
    {
        this.name = name;
    }
}

export class AsFile
{
    readonly path : string;

    constructor(path : string)
    {
        this.path = path;
    }
}

export type AsValue = string | number | boolean | AsEnum | AsFile | AsValue[] | { [key : string] : AsValue };

export function asEnum(name : string) : AsEnum
{
    return new AsEnum(name);
}

export function asFile(path : string) : AsFile
{
    return new AsFile(path);
}

export function asString(text : string) : string
{
    return `"${ text.replaceAll('\\', '\\\\').replaceAll('"', '\\"') }"`;
}

// Record keys are UTM's dictionary terms ("cpu cores"), which only resolve inside a `tell application "UTM"` block.
export function toAppleScript(value : AsValue) : string
{
    if(typeof value === 'string') { return asString(value); }
    if(typeof value === 'number' || typeof value === 'boolean') { return String(value); }
    if(value instanceof AsEnum) { return value.name; }
    if(value instanceof AsFile) { return `(POSIX file ${ asString(value.path) })`; }
    if(Array.isArray(value)) { return `{${ value.map(toAppleScript).join(', ') }}`; }

    const fields = Object.entries(value).map(([ key, field ]) => `${ key }:${ toAppleScript(field) }`);
    return `{${ fields.join(', ') }}`;
}

//----------------------------------------------------------------------------------------------------------------------
