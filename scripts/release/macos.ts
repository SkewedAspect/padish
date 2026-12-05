//----------------------------------------------------------------------------------------------------------------------
// macOS Release
//
// Builds the universal app and packs it into build/release: Velopack's update packages and portable zip, and a disk
// image with the app beside an Applications link. With PADISH_SIGN_IDENTITY set (ciKeychain.ts sets it in CI), the app
// and disk image are signed with that Developer ID, and with PADISH_NOTARY_PROFILE as well they're notarized and
// stapled. Without them the app is signed ad hoc, which still applies the hardened runtime and the entitlements, so
// what they allow can be tested here.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { rmSync, symlinkSync } from 'node:fs';
import { join } from 'node:path';

import {
    PACK_ID, PACK_TITLE, readProject, releaseFolder, repoFolder, resetFolder, stageFolder,
} from './lib/project.ts';
import { downloadLatestRelease, packRelease } from './lib/velopack.ts';

const CHANNEL = 'osx';

// codesign's name for an ad hoc signature, which needs no certificate.
const AD_HOC_IDENTITY = '-';

const project = readProject();
const identity = process.env.PADISH_SIGN_IDENTITY || AD_HOC_IDENTITY;
const keychain = process.env.PADISH_KEYCHAIN;
const notaryProfile = process.env.PADISH_NOTARY_PROFILE;
const keychainArgs = keychain ? [ '--keychain', keychain ] : [];

const appFolder = join(stageFolder, 'macos');
const appFile = join(appFolder, `${ PACK_TITLE }.app`);
const dmgFolder = join(stageFolder, 'dmg');
const dmgFile = join(releaseFolder, `padish-${ project.version }-macos.dmg`);
const outputFolder = join(releaseFolder, 'velopack', CHANNEL);

//----------------------------------------------------------------------------------------------------------------------

function run(command : string, args : string[]) : void
{
    execFileSync(command, args, { cwd: repoFolder, stdio: 'inherit' });
}

// notarytool exits 0 for a rejected submission, so the status decides; Apple's log says what it rejected.
function notarize(file : string, profile : string) : void
{
    const output = execFileSync('xcrun', [ 'notarytool', 'submit', file, '--keychain-profile', profile,
        ...keychainArgs, '--wait', '--output-format', 'json' ], { encoding: 'utf8' });
    const submission = JSON.parse(output) as { id : string; status : string };
    if(submission.status !== 'Accepted')
    {
        run('xcrun', [ 'notarytool', 'log', submission.id, '--keychain-profile', profile, ...keychainArgs ]);
        throw new Error(`Notarization of ${ file } ended as ${ submission.status }`);
    }
    run('xcrun', [ 'stapler', 'staple', file ]);
}

function validateApp(file : string) : void
{
    run('codesign', [ '--verify', '--deep', '--strict', file ]);
    const entitlements = execFileSync('codesign', [ '-d', '--entitlements', '-', '--xml', file ], { encoding: 'utf8' });
    if(!entitlements.includes('com.apple.security.cs.allow-jit'))
    {
        throw new Error(`${ file } is missing the JIT entitlement, so PCRE2 can't compile searches`);
    }
}

//----------------------------------------------------------------------------------------------------------------------

run('cmake', [ '--workflow', '--preset', 'macos-release' ]);

resetFolder(appFolder);
run('ditto', [ join(repoFolder, 'build', 'macos-release', `${ PACK_TITLE }.app`), appFile ]);

resetFolder(outputFolder);
downloadLatestRelease(project.homepage, CHANNEL, outputFolder);

packRelease({
    platform: 'osx',
    channel: CHANNEL,
    version: project.version,
    packFolder: appFile,
    mainExe: PACK_TITLE,
    outputFolder,
    platformArgs: [
        '--noInst', '--signAppIdentity', identity,
        '--signEntitlements', join(repoFolder, 'resources', 'macos', 'padish.entitlements'),
        ...(notaryProfile ? [ '--notaryProfile', notaryProfile ] : []), ...keychainArgs,
    ],
});

// The disk image gets the app from the portable zip: the copy vpk signed and gave its updater.
resetFolder(dmgFolder);
run('ditto', [ '-x', '-k', join(outputFolder, `${ PACK_ID }-${ CHANNEL }-Portable.zip`), dmgFolder ]);
validateApp(join(dmgFolder, `${ PACK_TITLE }.app`));
symlinkSync('/Applications', join(dmgFolder, 'Applications'));

rmSync(dmgFile, { force: true });
run('hdiutil', [ 'create', '-quiet', '-volname', PACK_TITLE, '-srcfolder', dmgFolder, '-format', 'ULFO', dmgFile ]);

if(identity !== AD_HOC_IDENTITY)
{
    run('codesign', [ '--sign', identity, '--timestamp', ...keychainArgs, dmgFile ]);
    if(notaryProfile) { notarize(dmgFile, notaryProfile); }
}

console.log(dmgFile);
console.log(outputFolder);

//----------------------------------------------------------------------------------------------------------------------
