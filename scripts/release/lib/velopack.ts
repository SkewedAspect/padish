//----------------------------------------------------------------------------------------------------------------------
// Velopack
//
// Runs vpk, Velopack's packaging tool, as the .NET local tool pinned in .config/dotnet-tools.json. Velopack wants vpk
// at the same version as its library, since vpk bundles the updater programs that library drives, so the pin has to
// match the library in cmake/dependencies.cmake.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';

import { PACK_AUTHORS, PACK_ID, PACK_TITLE, repoFolder } from './project.ts';

export type VelopackPlatform = 'osx' | 'win' | 'linux';

export interface PackOptions
{
    platform : VelopackPlatform;
    channel : string;
    version : string;
    packFolder : string;
    mainExe : string;
    outputFolder : string;

    // The platform's own options, such as signing on macOS or shortcuts on Windows.
    platformArgs : string[];
}

interface Dotnet
{
    command : string;
    env : typeof process.env;
}

let loadedDotnet : Dotnet | undefined;

//----------------------------------------------------------------------------------------------------------------------

function findDotnet() : Dotnet
{
    const env = { ...process.env, DOTNET_CLI_TELEMETRY_OPTOUT: '1', DOTNET_NOLOGO: '1' };
    try
    {
        execFileSync('dotnet', [ '--version' ], { env, stdio: 'ignore' });
        return { command: 'dotnet', env };
    }
    catch
    {
        // Microsoft's install script puts the SDK in ~/.dotnet without adding it to PATH.
        const userInstall = join(homedir(), '.dotnet');
        if(existsSync(join(userInstall, 'dotnet')))
        {
            return { command: join(userInstall, 'dotnet'), env: { ...env, DOTNET_ROOT: userInstall } };
        }
    }
    throw new Error('vpk needs the .NET SDK, version 8, 9 or 10. docs/releasing.md says how to install it.');
}

function validateVelopackPin() : void
{
    const manifest = JSON.parse(readFileSync(join(repoFolder, '.config', 'dotnet-tools.json'), 'utf8')) as {
        tools ?: { vpk ?: { version ?: string } };
    };
    const toolVersion = manifest.tools?.vpk?.version;
    const dependencies = readFileSync(join(repoFolder, 'cmake', 'dependencies.cmake'), 'utf8');
    const libraryVersion = /velopack\/releases\/download\/([^/]+)\//.exec(dependencies)?.[1];
    if(!toolVersion || toolVersion !== libraryVersion)
    {
        throw new Error(`vpk is pinned to ${ toolVersion ?? 'nothing' } in .config/dotnet-tools.json, but padish `
            + `links Velopack ${ libraryVersion ?? '(not found)' }. Pin both to the same version.`);
    }
}

function loadDotnet() : Dotnet
{
    if(!loadedDotnet)
    {
        validateVelopackPin();
        const dotnet = findDotnet();
        execFileSync(dotnet.command, [ 'tool', 'restore' ],
            { cwd: repoFolder, env: dotnet.env, stdio: [ 'ignore', 'ignore', 'inherit' ] });
        loadedDotnet = dotnet;
    }
    return loadedDotnet;
}

// The platform directive has to be vpk's first argument.
function runVelopack(args : string[], platform ?: VelopackPlatform, env : typeof process.env = {}) : void
{
    const dotnet = loadDotnet();
    const directive = platform ? [ `[${ platform }]` ] : [];
    execFileSync(dotnet.command, [ 'tool', 'run', 'vpk', ...directive, '--skip-updates', ...args ],
        { cwd: repoFolder, env: { ...dotnet.env, ...env }, stdio: 'inherit' });
}

//----------------------------------------------------------------------------------------------------------------------

// vpk builds the delta update from the last release's full package, so that package has to be in the output folder
// first. Without a token vpk can't see a private repository's releases; the pack then has no delta, which only makes
// that update a full download. With a token, a failed download stops the release.
export function downloadLatestRelease(homepage : string, channel : string, outputFolder : string) : void
{
    const token = process.env.GITHUB_TOKEN;
    const args = [ 'download', 'github', '--repoUrl', homepage, '--channel', channel, '--outputDir', outputFolder ];
    if(token)
    {
        runVelopack(args, undefined, { VPK_TOKEN: token });
        return;
    }

    const dotnet = loadDotnet();
    try
    {
        execFileSync(dotnet.command, [ 'tool', 'run', 'vpk', '--skip-updates', ...args ],
            { cwd: repoFolder, env: dotnet.env, stdio: 'pipe' });
    }
    catch(error)
    {
        const output = error instanceof Error && 'stdout' in error && 'stderr' in error
            ? `${ String(error.stdout) }${ String(error.stderr) }`.trim()
            : '';
        console.warn(`Couldn't download the last ${ channel } release, so the pack has no delta. Without GITHUB_TOKEN `
            + `that's expected while the repository is private.${ output ? `\n${ output }` : '' }`);
    }
}

export function packRelease(options : PackOptions) : void
{
    runVelopack([
        'pack', '--packId', PACK_ID, '--packVersion', options.version, '--packTitle', PACK_TITLE,
        '--packAuthors', PACK_AUTHORS, '--packDir', options.packFolder, '--mainExe', options.mainExe,
        '--channel', options.channel, '--outputDir', options.outputFolder, '--yes', ...options.platformArgs,
    ], options.platform);
}

//----------------------------------------------------------------------------------------------------------------------
