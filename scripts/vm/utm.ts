//----------------------------------------------------------------------------------------------------------------------
// UTM access
//
// Every AppleScript call blocks while UTM shows a dialog, so each one runs with a timeout.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync, spawnSync } from 'node:child_process';
import { closeSync, openSync } from 'node:fs';

// Models
import type { AsValue } from './applescript.ts';

// Utils
import { asString, toAppleScript } from './applescript.ts';

export type VmStatus = 'stopped' | 'starting' | 'started' | 'pausing' | 'paused' | 'resuming' | 'stopping' | 'missing';

export function runAppleScript(body : string, timeoutSeconds = 60) : string
{
    const script = [
        'tell application "UTM"',
        `with timeout of ${ timeoutSeconds } seconds`,
        body,
        'end timeout',
        'end tell',
    ].join('\n');
    const result = spawnSync('osascript', [ '-' ], {
        input: script,
        encoding: 'utf8',
        timeout: (timeoutSeconds + 10) * 1000,
    });

    if(result.error || result.status === null || /\(-1712\)/.test(result.stderr))
    {
        throw new Error(`UTM did not answer within ${ timeoutSeconds } s. It may be showing a dialog; check its `
            + 'window.');
    }

    if(result.status !== 0)
    {
        throw new Error(`AppleScript failed: ${ result.stderr.trim() }`);
    }

    return result.stdout.trim();
}

function vmRef(vmName : string) : string
{
    return `virtual machine named ${ asString(vmName) }`;
}

export function status(vmName : string) : VmStatus
{
    const vm = vmRef(vmName);
    const out = runAppleScript(`if exists ${ vm } then\nreturn status of ${ vm }\nend if\nreturn "missing"`);
    return out as VmStatus;
}

export function create(configuration : Record<string, AsValue>) : void
{
    const properties = `{backend:qemu, configuration:${ toAppleScript(configuration) }}`;
    runAppleScript(`make new virtual machine with properties ${ properties }`, 300);
}

// UTM can't evaluate `drives of (configuration of vm)` in one expression, and a record only takes new keys by
// concatenation (the left side wins), so changes go through variables and `&`.
export function updateConfiguration(vmName : string, changes : string) : void
{
    runAppleScript([
        `set vm to ${ vmRef(vmName) }`,
        'set cfg to configuration of vm',
        changes,
        'update configuration of vm with cfg',
    ].join('\n'), 120);
}

export function growFirstDrive(vmName : string, guestSizeMiB : number) : void
{
    updateConfiguration(vmName, [
        'set dl to drives of cfg',
        `set d1 to {guest size:${ guestSizeMiB }} & (item 1 of dl)`,
        'set cfg to {drives:{d1} & (rest of dl)} & cfg',
    ].join('\n'));
}

export function removeRemovableDrives(vmName : string) : void
{
    updateConfiguration(vmName, [
        'set kept to {}',
        'repeat with d in (drives of cfg)',
        'if removable of d is false then set end of kept to (contents of d)',
        'end repeat',
        'set cfg to {drives:kept} & cfg',
    ].join('\n'));
}

export function start(vmName : string) : void
{
    runAppleScript(`start ${ vmRef(vmName) }`, 120);
}

export function stop(vmName : string, method : 'request' | 'force' | 'kill') : void
{
    runAppleScript(`stop ${ vmRef(vmName) } by ${ method }`, 120);
}

export function remove(vmName : string) : void
{
    runAppleScript(`delete ${ vmRef(vmName) }`, 120);
}

export function captureScreen(vmName : string, pngPath : string) : void
{
    runAppleScript(`capture screen ${ vmRef(vmName) } to (POSIX file ${ asString(pngPath) })`);
}

export function keystroke(vmName : string, text : string) : void
{
    const parts = text.split('\n').map((part) => asString(part));
    runAppleScript(`input keystroke ${ vmRef(vmName) } text ${ parts.join(' & return & ') }`);
}

export function utmctl(args : string[], quiet = false, stdinFile ?: string) : number
{
    const stdin = stdinFile === undefined ? 'ignore' : openSync(stdinFile, 'r');
    try
    {
        const output = quiet ? 'ignore' : 'inherit';
        const result = spawnSync('utmctl', args, { stdio: [ stdin, output, output ] });
        return result.status ?? 1;
    }
    finally
    {
        if(typeof stdin === 'number') { closeSync(stdin); }
    }
}

export function vmID(vmName : string) : string
{
    return runAppleScript(`return id of ${ vmRef(vmName) }`);
}

// The scheduling priority of the VM's QEMU process: 31 is normal, 4 means macOS is throttling it in the background.
export function qemuPriority(vmName : string) : number | undefined
{
    const uuid = vmID(vmName);
    const lines = execFileSync('ps', [ '-axww', '-o', 'pid=,pri=,args=' ], { encoding: 'utf8' }).split('\n');
    const line = lines.find((candidate) => candidate.includes('-softmmu') && candidate.includes(`-uuid ${ uuid }`));
    const pri = line?.trim().split(/\s+/)[1];
    return pri === undefined ? undefined : Number(pri);
}

//----------------------------------------------------------------------------------------------------------------------
