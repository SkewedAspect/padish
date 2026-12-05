//----------------------------------------------------------------------------------------------------------------------
// CI Keychain
//
// Sets up Developer ID signing on a CI Mac from the five signing secrets. The certificate goes into a keychain of its
// own, searched ahead of the others so codesign can build its chain, and the App Store Connect API key becomes a
// notarytool profile stored in that keychain. Then it hands macos.ts PADISH_SIGN_IDENTITY, PADISH_KEYCHAIN and
// PADISH_NOTARY_PROFILE: through $GITHUB_ENV in GitHub Actions, otherwise as export lines to eval. On a developer's
// Mac, `--delete` takes the keychain away again.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { randomBytes } from 'node:crypto';
import { appendFileSync, existsSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const NOTARY_PROFILE = 'padish';
const INTERMEDIATE_URL = 'https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer';

const keychain = join(process.env.RUNNER_TEMP ?? tmpdir(), 'padish-signing.keychain-db');

//----------------------------------------------------------------------------------------------------------------------

function getSecret(name : string) : string
{
    const value = process.env[name];
    if(!value) { throw new Error(`${ name } isn't set; docs/releasing.md lists the signing secrets`); }
    return value;
}

function security(args : string[]) : string
{
    return execFileSync('security', args, { encoding: 'utf8' });
}

function listKeychains() : string[]
{
    return security([ 'list-keychains', '-d', 'user' ]).split('\n').map((line) => line.trim().replace(/^"|"$/g, ''))
        .filter(Boolean);
}

// GitLab's file variables hold a path to the file; GitHub's secrets hold its contents, base64-encoded for the
// certificate. A path names the .p12 itself, as electron-builder reads CSC_LINK.
function writeCertificate(folder : string, certificate : string) : string
{
    if(existsSync(certificate)) { return certificate; }
    const certificateFile = join(folder, 'developerID.p12');
    writeFileSync(certificateFile, Buffer.from(certificate, 'base64'), { mode: 0o600 });
    return certificateFile;
}

function writeAPIKey(folder : string, key : string, keyID : string) : string
{
    if(existsSync(key)) { return key; }
    const keyFile = join(folder, `AuthKey_${ keyID }.p8`);
    writeFileSync(keyFile, key, { mode: 0o600 });
    return keyFile;
}

// delete-keychain also takes it off the search list.
function deleteKeychain() : void
{
    if(existsSync(keychain)) { security([ 'delete-keychain', keychain ]); }
}

function findIdentity() : string
{
    const listing = security([ 'find-identity', '-v', '-p', 'codesigning', keychain ]);
    const identity = /"(Developer ID Application: [^"]+)"/.exec(listing)?.[1];
    if(!identity)
    {
        throw new Error(`The certificate in CSC_LINK isn't a Developer ID Application identity:\n${ listing }`);
    }
    return identity;
}

async function createKeychain() : Promise<void>
{
    // All five first, so a missing one stops this before anything is created.
    const certificate = getSecret('CSC_LINK');
    const certificatePassword = getSecret('CSC_KEY_PASSWORD');
    const apiKey = getSecret('APPLE_API_KEY');
    const keyID = getSecret('APPLE_API_KEY_ID');
    const issuer = getSecret('APPLE_API_ISSUER');

    const password = randomBytes(24).toString('base64');
    const secretsFolder = mkdtempSync(join(tmpdir(), 'padish-signing-'));
    try
    {
        security([ 'create-keychain', '-p', password, keychain ]);
        security([ 'set-keychain-settings', '-lut', '21600', keychain ]);
        security([ 'unlock-keychain', '-p', password, keychain ]);

        const certificateFile = writeCertificate(secretsFolder, certificate);
        security([ 'import', certificateFile, '-k', keychain, '-P', certificatePassword, '-T', '/usr/bin/codesign' ]);

        // Apple's Developer ID intermediate, so signatures carry the whole chain.
        const response = await fetch(INTERMEDIATE_URL);
        if(!response.ok) { throw new Error(`Couldn't download ${ INTERMEDIATE_URL }: ${ response.status }`); }
        const intermediateFile = join(secretsFolder, 'developerIDG2.cer');
        writeFileSync(intermediateFile, Buffer.from(await response.arrayBuffer()));
        security([ 'import', intermediateFile, '-k', keychain ]);

        // Lets codesign use the key without asking, which a headless runner can't answer.
        security([ 'set-key-partition-list', '-S', 'apple-tool:,apple:,codesign:', '-s', '-k', password, keychain ]);
        security([ 'list-keychains', '-d', 'user', '-s', keychain, ...listKeychains() ]);

        // Its output goes to stderr, since stdout carries the export lines.
        const keyFile = writeAPIKey(secretsFolder, apiKey, keyID);
        execFileSync('xcrun', [ 'notarytool', 'store-credentials', NOTARY_PROFILE, '--key', keyFile, '--key-id', keyID,
            '--issuer', issuer, '--keychain', keychain ], { stdio: [ 'ignore', 2, 2 ] });
    }
    finally
    {
        rmSync(secretsFolder, { recursive: true, force: true });
    }
}

function exportSettings(identity : string) : void
{
    const settings = {
        PADISH_SIGN_IDENTITY: identity,
        PADISH_KEYCHAIN: keychain,
        PADISH_NOTARY_PROFILE: NOTARY_PROFILE,
    };
    const githubEnv = process.env.GITHUB_ENV;
    for(const [ name, value ] of Object.entries(settings))
    {
        if(githubEnv) { appendFileSync(githubEnv, `${ name }=${ value }\n`); }
        else { console.log(`export ${ name }='${ value.replaceAll('\'', '\'\\\'\'') }'`); }
    }
}

//----------------------------------------------------------------------------------------------------------------------

if(process.argv.includes('--delete'))
{
    deleteKeychain();
}
else
{
    // A keychain left by a run that failed partway would hold the key unlocked, on the search list, for hours.
    deleteKeychain();
    try
    {
        await createKeychain();
        exportSettings(findIdentity());
    }
    catch(error)
    {
        deleteKeychain();
        throw error;
    }
}

//----------------------------------------------------------------------------------------------------------------------
