//----------------------------------------------------------------------------------------------------------------------
// Linux Release
//
// Builds padish in the Ubuntu 22.04 image from scripts/linux, so the binary runs on any distribution with glibc 2.35 or
// newer, and packs it into build/release. Needs Docker, which emulates x86_64 on an ARM machine.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { cpSync, mkdirSync, readFileSync, rmSync } from 'node:fs';
import { userInfo } from 'node:os';
import { join, resolve } from 'node:path';

const repoFolder = resolve(import.meta.dirname, '..', '..');
const releaseFolder = join(repoFolder, 'build', 'release');
const IMAGE = 'padish-linux:x64';
const PLATFORM = 'linux/amd64';

//----------------------------------------------------------------------------------------------------------------------

function readVersion() : string
{
    const listing = readFileSync(join(repoFolder, 'CMakeLists.txt'), 'utf8');
    const version = /project\(padish VERSION (\S+)/.exec(listing)?.[1];
    if(!version) { throw new Error('CMakeLists.txt has no project(padish VERSION ...)'); }
    return version;
}

// The repository is mounted at /src and the container runs as this user, so what it builds is ours to delete.
function runInContainer(script : string) : void
{
    const { uid, gid } = userInfo();
    execFileSync('docker', [
        'run', '--rm', '--platform', PLATFORM, '-u', `${ uid }:${ gid }`, '-v', `${ repoFolder }:/src`, '-w', '/src',
        '-e', 'CCACHE_DIR=/src/build/ccache-linux', IMAGE, 'bash', '-ec', script,
    ], { stdio: 'inherit' });
}

//----------------------------------------------------------------------------------------------------------------------

const version = readVersion();
const name = `padish-${ version }-linux-x64`;
const stageFolder = join(releaseFolder, 'linux-x64');

execFileSync('docker', [ 'build', '-q', '--platform', PLATFORM, '-t', IMAGE, join(repoFolder, 'scripts', 'linux') ],
    { stdio: 'inherit' });
runInContainer('cmake --workflow --preset linux-release');

// The tarball unpacks to one padish folder, with the fonts beside the binary where padish looks for them.
rmSync(stageFolder, { recursive: true, force: true });
mkdirSync(join(stageFolder, 'padish'), { recursive: true });
cpSync(join(repoFolder, 'build', 'linux-release', 'fonts'), join(stageFolder, 'padish', 'fonts'), { recursive: true });
for(const file of [ 'LICENSE', 'THIRD_PARTY_NOTICES.md' ])
{
    cpSync(join(repoFolder, file), join(stageFolder, 'padish', file));
}

runInContainer([
    'strip -o build/release/linux-x64/padish/padish build/linux-release/padish',
    `tar --owner=0 --group=0 --numeric-owner -czf build/release/${ name }.tar.gz -C build/release/linux-x64 padish`,
].join('\n'));

console.log(join(releaseFolder, `${ name }.tar.gz`));

//----------------------------------------------------------------------------------------------------------------------
