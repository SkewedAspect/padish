//----------------------------------------------------------------------------------------------------------------------
// Linux Release
//
// Builds padish in the Ubuntu 22.04 image from scripts/linux, so the binary runs on any distribution with glibc 2.35 or
// newer, and packs it into build/release: a tarball, and Velopack's AppImage and update packages. The AppImage needs
// mksquashfs: squashfs-tools on Linux, `brew install squashfs` on macOS.
//----------------------------------------------------------------------------------------------------------------------

import { renameSync } from 'node:fs';
import { join } from 'node:path';

import { buildInContainer } from './lib/container.ts';
import { LEGAL_FILES, readProject, releaseFolder, repoFolder, resetFolder, stageFolder } from './lib/project.ts';
import { downloadLatestRelease, packRelease } from './lib/velopack.ts';

const CHANNEL = 'linux-x64';

const project = readProject();
const tarballName = `padish-${ project.version }-linux-x64.tar.gz`;
const outputFolder = join(stageFolder, 'linux');
const channelFolder = join(releaseFolder, 'velopack', CHANNEL);

//----------------------------------------------------------------------------------------------------------------------

// The tarball unpacks to one padish folder, with the fonts beside the binary where padish looks for them. The AppImage
// holds the same folder.
buildInContainer({
    image: 'padish-linux:x64',
    imageFolder: join(repoFolder, 'scripts', 'linux'),
    cacheVolume: 'padish-linux-build',
    script: [
        'cmake --preset linux-release -B /work/build',
        'cmake --build /work/build',
        'mkdir -p /work/out/padish',
        'strip -o /work/out/padish/padish /work/build/padish',
        'cp -R /work/build/fonts /work/out/padish/',
        `cp ${ LEGAL_FILES.join(' ') } /work/out/padish/`,
        `tar --owner=0 --group=0 --numeric-owner -czf /work/out/${ tarballName } -C /work/out padish`,
    ].join('\n'),
    outputFolder,
});
renameSync(join(outputFolder, tarballName), join(releaseFolder, tarballName));

resetFolder(channelFolder);
downloadLatestRelease(project.homepage, CHANNEL, channelFolder);
packRelease({
    platform: 'linux',
    channel: CHANNEL,
    version: project.version,
    packFolder: join(outputFolder, 'padish'),
    mainExe: 'padish',
    outputFolder: channelFolder,
    platformArgs: [
        '--runtime', CHANNEL, '--icon', join(repoFolder, 'resources', 'linux', 'padish.png'),
        '--categories', 'Utility;TextEditor',
    ],
});

console.log(join(releaseFolder, tarballName));
console.log(channelFolder);

//----------------------------------------------------------------------------------------------------------------------
