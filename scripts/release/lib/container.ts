//----------------------------------------------------------------------------------------------------------------------
// Container Builds
//
// The source goes into the container and the results come out as tar streams, never through a bind mount, so Docker
// can run on another machine: point DOCKER_HOST or a Docker context at an x86_64 host to build faster than an ARM Mac
// emulating one. A named volume on the Docker host keeps the build folder between runs, so later builds are
// incremental.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { existsSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { repoFolder, resetFolder } from './project.ts';

// Both images run x86_64 toolchains.
const PLATFORM = 'linux/amd64';

export interface ContainerBuildOptions
{
    image : string;

    // The folder holding the image's Dockerfile.
    imageFolder : string;

    // The Docker volume that keeps /work/build between runs.
    cacheVolume : string;

    // Runs in bash with the working tree in /work/src as the current folder. Whatever it leaves in /work/out is copied
    // into outputFolder.
    script : string;
    outputFolder : string;
}

//----------------------------------------------------------------------------------------------------------------------

// The working tree as git sees it: tracked files and new files that aren't ignored, less any deleted ones.
function listSourceFiles() : string[]
{
    const listing = execFileSync('git', [ 'ls-files', '-z', '--cached', '--others', '--exclude-standard' ],
        { cwd: repoFolder, encoding: 'utf8' });
    return [ ...new Set(listing.split('\0')) ].filter((file) => file && existsSync(join(repoFolder, file)));
}

export function shellQuote(text : string) : string
{
    return `'${ text.replaceAll('\'', '\'\\\'\'') }'`;
}

export function buildInContainer(options : ContainerBuildOptions) : void
{
    execFileSync('docker', [ 'build', '-q', '--platform', PLATFORM, '-t', options.image, options.imageFolder ],
        { stdio: [ 'ignore', 'ignore', 'inherit' ] });

    // The build's own output goes to stderr, keeping stdout for the results' tar stream on fd 3.
    const inner = [
        'exec 3>&1 1>&2',
        'rm -rf /work/src /work/out',
        'mkdir -p /work/src /work/out',
        'tar -xzf - -C /work/src',
        'cd /work/src',
        options.script,
        'tar -czf - -C /work/out . >&3',
    ].join('\n');
    const pipeline = 'set -o pipefail; COPYFILE_DISABLE=1 tar -czf - --no-xattrs --null -T "$1" '
        + '| docker run --rm -i --platform "$2" -v "$3:/work/build" "$4" bash -ec "$5" | tar -xzf - -C "$6"';

    const tempFolder = mkdtempSync(join(tmpdir(), 'padish-release-'));
    try
    {
        const listFile = join(tempFolder, 'files');
        writeFileSync(listFile, listSourceFiles().join('\0'));
        resetFolder(options.outputFolder);
        execFileSync('bash', [ '-c', pipeline, 'bash', listFile, PLATFORM, options.cacheVolume, options.image, inner,
            options.outputFolder ], { cwd: repoFolder, stdio: 'inherit' });
    }
    finally
    {
        rmSync(tempFolder, { recursive: true, force: true });
    }
}

//----------------------------------------------------------------------------------------------------------------------
