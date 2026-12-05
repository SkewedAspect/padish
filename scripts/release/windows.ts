//----------------------------------------------------------------------------------------------------------------------
// Windows Release
//
// Cross-compiles padish for each Windows target in the image from scripts/cross, then packs it into build/release:
// Velopack's Setup.exe and portable zip for Windows 10 and 11 on x64 and ARM64, and plain zips for Windows 7 and XP,
// where Velopack can't run. vpk packs Windows releases on macOS and Linux as well, without Wine.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { rmSync } from 'node:fs';
import { join } from 'node:path';

import { buildInContainer, shellQuote } from './lib/container.ts';
import { LEGAL_FILES, readProject, releaseFolder, repoFolder, resetFolder, stageFolder } from './lib/project.ts';
import { downloadLatestRelease, packRelease } from './lib/velopack.ts';

interface BaseTarget
{
    // The target's build folder and stage folder.
    name : string;

    // A toolchain file in scripts/cross/toolchains.
    toolchain : string;
    cmakeArgs : string[];
}

interface VelopackTarget extends BaseTarget
{
    kind : 'velopack';

    // Velopack's channel, which is also its runtime ID.
    channel : string;
}

interface ZipTarget extends BaseTarget
{
    kind : 'zip';

    // Names the zip: padish-<version>-<label>.zip.
    label : string;
}

type AnyTarget = VelopackTarget | ZipTarget;

const targets : AnyTarget[] = [
    { kind: 'velopack', name: 'x64', toolchain: 'x64', cmakeArgs: [ '-DPADISH_UPDATER=ON' ], channel: 'win-x64' },
    { kind: 'velopack', name: 'arm64', toolchain: 'arm64', cmakeArgs: [ '-DPADISH_UPDATER=ON' ], channel: 'win-arm64' },
    { kind: 'zip', name: 'win7', toolchain: 'win7', cmakeArgs: [], label: 'windows7-x64' },
    { kind: 'zip', name: 'xp', toolchain: 'xp', cmakeArgs: [ '-DPADISH_WX_3_2=ON' ], label: 'windowsxp-x86' },
];

const project = readProject();
const outputFolder = join(stageFolder, 'windows');

//----------------------------------------------------------------------------------------------------------------------

// Each target builds in its own folder of the cache volume and leaves padish/ in /work/out/<name>: the stripped exe,
// Velopack's DLL when it has the updater, the fonts padish loads from beside itself, and the legal files.
function buildTargetScript(target : AnyTarget) : string
{
    const build = `/work/build/${ target.name }`;
    const out = `/work/out/${ target.name }/padish`;
    const configure = [ 'cmake', '-S', '/work/src', '-B', build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
        '-DPADISH_BUILD_TESTS=OFF', `-DCMAKE_TOOLCHAIN_FILE=/opt/toolchains/${ target.toolchain }.cmake`,
        ...target.cmakeArgs ];
    return [
        configure.map(shellQuote).join(' '),
        `cmake --build ${ build }`,
        `mkdir -p ${ out }`,
        `strip="$(sed -n 's/^CMAKE_STRIP:FILEPATH=//p' ${ build }/CMakeCache.txt)"`,
        `"$strip" -o ${ out }/padish.exe ${ build }/padish.exe`,
        `cp -R ${ build }/fonts ${ out }/`,
        `if [ -f ${ build }/velopack_libc.dll ]; then cp ${ build }/velopack_libc.dll ${ out }/; fi`,
        `cp ${ LEGAL_FILES.join(' ') } ${ out }/`,
    ].join('\n');
}

//----------------------------------------------------------------------------------------------------------------------

buildInContainer({
    image: 'padish-cross',
    imageFolder: join(repoFolder, 'scripts', 'cross'),
    cacheVolume: 'padish-windows-build',
    script: targets.map(buildTargetScript).join('\n'),
    outputFolder,
});

for(const target of targets)
{
    const targetFolder = join(outputFolder, target.name);
    if(target.kind === 'velopack')
    {
        const channelFolder = join(releaseFolder, 'velopack', target.channel);
        resetFolder(channelFolder);
        downloadLatestRelease(project.homepage, target.channel, channelFolder);
        packRelease({
            platform: 'win',
            channel: target.channel,
            version: project.version,
            packFolder: join(targetFolder, 'padish'),
            mainExe: 'padish.exe',
            outputFolder: channelFolder,
            platformArgs: [
                '--runtime', target.channel, '--icon', join(repoFolder, 'resources', 'windows', 'padish.ico'),
                '--shortcuts', 'StartMenuRoot',
            ],
        });
        console.log(channelFolder);
    }
    else
    {
        const zipFile = join(releaseFolder, `padish-${ project.version }-${ target.label }.zip`);
        rmSync(zipFile, { force: true });
        execFileSync('zip', [ '-q', '-r', '-X', zipFile, 'padish' ], { cwd: targetFolder, stdio: 'inherit' });
        console.log(zipFile);
    }
}

//----------------------------------------------------------------------------------------------------------------------
