//----------------------------------------------------------------------------------------------------------------------
// Install media
//
// Generated discs hold the guest password, so they are written outside the repo.
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync } from 'node:child_process';
import { randomBytes } from 'node:crypto';
import { copyFileSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';

// Models
import type { Guest } from './guests.ts';

export const stateDir = join(homedir(), 'Library', 'Application Support', 'padish-vm');
export const sshKey = join(homedir(), '.ssh', 'padish_vm');

const scriptDir = import.meta.dirname;
const KEYCHAIN_SERVICE = 'padish-vm';
const GUEST_TOOLS_URL = 'https://getutm.app/downloads/utm-guest-tools-latest.iso';
const QEMU_GA_XP_URL = 'https://fedorapeople.org/groups/virt/virtio-win/direct-downloads/archive-qemu-ga/'
    + 'qemu-ga-win-100.0.0.0-3.el7ev/qemu-ga-x86.msi';
const QEMU_GA_XP_SHA256 = '894ed1c72fc7155c1ddd5c49596b13722d3af6698957f6b051f5c445968e9c93';
const UBUNTU_IMAGE_NAME = 'ubuntu-26.04-server-cloudimg-arm64.img';
const UBUNTU_IMAGE_URL = `https://cloud-images.ubuntu.com/releases/26.04/release/${ UBUNTU_IMAGE_NAME }`;

interface LocalConfig
{
    // Install ISO for each Windows guest, by guest name.
    media : Record<string, string>;
    timeZone : string;
}

export function loadLocalConfig() : LocalConfig
{
    const path = join(scriptDir, 'vm.local.json');
    if(!existsSync(path))
    {
        throw new Error(`Missing ${ path }. Copy vm.local.example.json and fill in the ISO paths.`);
    }

    const config = JSON.parse(readFileSync(path, 'utf8')) as LocalConfig;
    for(const [ name, iso ] of Object.entries(config.media))
    {
        config.media[name] = iso.replace(/^~/, homedir());
    }

    return config;
}

function getKeychainValue(account : string) : string | undefined
{
    try
    {
        return execFileSync('security', [ 'find-generic-password', '-s', KEYCHAIN_SERVICE, '-a', account, '-w' ],
            { encoding: 'utf8', stdio: [ 'ignore', 'pipe', 'ignore' ] }).trim();
    }
    catch
    {
        return undefined;
    }
}

export function getOrCreateGuestPassword() : string
{
    const existing = getKeychainValue('dev');
    if(existing) { return existing; }

    // Upper, lower and a digit, for Windows' complexity rule.
    const password = `${ randomBytes(12).toString('base64url') }Aa1`;
    execFileSync('security', [ 'add-generic-password', '-s', KEYCHAIN_SERVICE, '-a', 'dev', '-w', password ]);
    return password;
}

function getProductKey(guest : Guest) : string
{
    if(guest.install.kind !== 'windows') { throw new Error(`${ guest.name } is not a Windows guest`); }

    const key = guest.install.productKey;
    if('generic' in key) { return key.generic; }

    const stored = getKeychainValue(key.keychainAccount);
    if(!stored)
    {
        throw new Error(`No product key in the Keychain. Add it with:\n  security add-generic-password -s ${
            KEYCHAIN_SERVICE } -a ${ key.keychainAccount } -w '<key>'`);
    }

    return stored;
}

function download(url : string, path : string) : void
{
    mkdirSync(join(path, '..'), { recursive: true });
    execFileSync('curl', [ '-fsSL', '-o', `${ path }.part`, url ], { stdio: 'inherit' });
    execFileSync('mv', [ `${ path }.part`, path ]);
}

function sha256(path : string) : string
{
    return execFileSync('shasum', [ '-a', '256', path ], { encoding: 'utf8' }).split(' ')[0] ?? '';
}

export function getUbuntuImage() : string
{
    const path = join(stateDir, 'cache', 'ubuntu-26.04-server-cloudimg-arm64.img');
    if(existsSync(path)) { return path; }

    const sums = execFileSync('curl', [ '-fsL', new URL('SHA256SUMS', UBUNTU_IMAGE_URL).href ], { encoding: 'utf8' });
    const expected = sums.split('\n').find((line) => line.endsWith(`*${ UBUNTU_IMAGE_NAME }`))?.split(' ')[0];
    download(UBUNTU_IMAGE_URL, path);
    if(!expected || sha256(path) !== expected)
    {
        rmSync(path);
        throw new Error('The Ubuntu cloud image does not match its published SHA-256');
    }

    return path;
}

function getGuestToolsISO() : string
{
    const path = join(stateDir, 'cache', 'utm-guest-tools-latest.iso');
    if(!existsSync(path)) { download(GUEST_TOOLS_URL, path); }
    return path;
}

function fillTemplate(template : string, values : Record<string, string>) : string
{
    return template.replace(/\{\{(\w+)\}\}/g, (_match, name : string) =>
    {
        const value = values[name];
        if(value === undefined) { throw new Error(`Template value ${ name } is missing`); }
        return value;
    });
}

function escapeXML(text : string) : string
{
    return text.replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('>', '&gt;').replaceAll('"', '&quot;');
}

function buildISO(sourceDir : string, label : string, isoPath : string) : void
{
    rmSync(isoPath, { force: true });
    execFileSync('hdiutil', [ 'makehybrid', '-quiet', '-iso', '-joliet', '-default-volume-name', label, '-o', isoPath,
        sourceDir ]);
}

function withMountedISO(iso : string, use : (mount : string) => void) : void
{
    const attached = execFileSync('hdiutil', [ 'attach', '-readonly', '-nobrowse', iso ],
        { encoding: 'utf8', stdio: [ 'ignore', 'pipe', 'ignore' ] });
    const mount = attached.split('\n')
        .map((line) => line.split('\t').at(-1) ?? '')
        .find((cell) => cell.startsWith('/Volumes/'));
    if(!mount) { throw new Error(`Could not mount ${ iso }`); }

    try
    {
        use(mount);
    }
    finally
    {
        execFileSync('hdiutil', [ 'detach', mount ], { stdio: 'ignore' });
    }
}

function createEmptyDir(path : string) : string
{
    rmSync(path, { recursive: true, force: true });
    mkdirSync(path, { recursive: true });
    return path;
}

export function buildUbuntuSeed(guest : Guest) : string
{
    const dir = createEmptyDir(join(stateDir, guest.name, 'seed'));
    const publicKey = readFileSync(`${ sshKey }.pub`, 'utf8').trim();
    const template = readFileSync(join(scriptDir, 'ubuntu', 'userData.yaml'), 'utf8');

    writeFileSync(join(dir, 'user-data'), fillTemplate(template, { SSH_KEY: publicKey }));
    const metaData = `instance-id: ${ guest.vmName }-${ Date.now() }\nlocal-hostname: ${ guest.vmName }\n`;
    writeFileSync(join(dir, 'meta-data'), metaData);

    const iso = join(stateDir, guest.name, 'seed.iso');
    buildISO(dir, 'cidata', iso);
    return iso;
}

export function buildWindowsSetupDisc(guest : Guest) : string
{
    if(guest.install.kind !== 'windows') { throw new Error(`${ guest.name } is not a Windows guest`); }

    const dir = createEmptyDir(join(stateDir, guest.name, 'setup'));
    const template = readFileSync(join(scriptDir, 'windows', 'autounattend.xml'), 'utf8');
    writeFileSync(join(dir, 'autounattend.xml'), fillTemplate(template, {
        ARCH: guest.install.unattendArch,
        IMAGE_NAME: escapeXML(guest.install.imageName),
        PRODUCT_KEY: escapeXML(getProductKey(guest)),
        PASSWORD: escapeXML(getOrCreateGuestPassword()),
        COMPUTER_NAME: guest.vmName,
        TIME_ZONE: escapeXML(loadLocalConfig().timeZone),
    }));
    copyFileSync(join(scriptDir, 'windows', 'setup.ps1'), join(dir, 'padish-setup.ps1'));
    copyFileSync(`${ sshKey }.pub`, join(dir, 'authorized_keys'));

    withMountedISO(getGuestToolsISO(), (mount) =>
    {
        const installer = readdirSync(mount).find((file) => /^utm-guest-tools-.*\.exe$/.test(file));
        if(!installer) { throw new Error('The UTM guest tools ISO has no installer'); }
        copyFileSync(join(mount, installer), join(dir, installer));
    });

    const iso = join(stateDir, guest.name, 'setup.iso');
    buildISO(dir, 'PADISHSETUP', iso);
    rmSync(dir, { recursive: true });
    return iso;
}

// XP's answer file takes a time zone index rather than the name later Windows versions use.
const XP_TIME_ZONE_INDEXES : Record<string, number> = {
    'Pacific Standard Time': 4,
    'Mountain Standard Time': 10,
    'Central Standard Time': 20,
    'Eastern Standard Time': 35,
    'UTC': 85,
};

function getQemuGuestAgentXP() : string
{
    const path = join(stateDir, 'cache', 'qemu-ga-x86-100.0.0.0.msi');
    if(!existsSync(path)) { download(QEMU_GA_XP_URL, path); }
    if(sha256(path) !== QEMU_GA_XP_SHA256) { throw new Error(`${ path } does not match its expected SHA-256`); }
    return path;
}

// The install ISO is copied, its answer file replaced and $OEM$ added, then rebuilt with the original boot image.
export function buildXPInstallISO(guest : Guest) : string
{
    const sourceISO = loadLocalConfig().media[guest.name];
    if(!sourceISO) { throw new Error(`vm.local.json has no install ISO for ${ guest.name }`); }

    const timeZone = loadLocalConfig().timeZone;
    const timeZoneIndex = XP_TIME_ZONE_INDEXES[timeZone];
    if(timeZoneIndex === undefined) { throw new Error(`No XP time zone index for "${ timeZone }" in media.ts`); }

    const work = createEmptyDir(join(stateDir, guest.name, 'iso'));
    const tree = join(work, 'tree');
    withMountedISO(sourceISO, (mount) => execFileSync('ditto', [ mount, tree ]));
    execFileSync('chmod', [ '-R', 'u+w', tree ]);

    // The product key comes from the answer file already on the user's disc.
    const sifPath = join(tree, 'I386', 'WINNT.SIF');
    const productKey = /^\s*ProductKey\s*=\s*"?([A-Z0-9-]+)"?/mi.exec(readFileSync(sifPath, 'latin1'))?.[1];
    if(!productKey) { throw new Error(`${ sourceISO } has no ProductKey in I386\\WINNT.SIF`); }

    const template = readFileSync(join(scriptDir, 'windows', 'xp', 'winnt.sif'), 'utf8');
    const sif = fillTemplate(template, {
        PASSWORD: getOrCreateGuestPassword(),
        TIME_ZONE_INDEX: String(timeZoneIndex),
        PRODUCT_KEY: productKey,
        COMPUTER_NAME: guest.vmName,
    });
    writeFileSync(sifPath, sif.replace(/\r?\n/g, '\r\n'), 'latin1');

    const padishDir = join(tree, '$OEM$', '$1', 'padish');
    mkdirSync(join(padishDir, 'drivers'), { recursive: true });
    copyFileSync(join(scriptDir, 'windows', 'xp', 'setup.cmd'), join(padishDir, 'setup.cmd'));
    copyFileSync(getQemuGuestAgentXP(), join(padishDir, 'qemu-ga-x86.msi'));
    withMountedISO(getGuestToolsISO(), (mount) =>
    {
        const driver = join(mount, 'Drivers', 'vioserial', 'xp', 'x86');
        execFileSync('ditto', [ driver, join(padishDir, 'drivers', 'vioserial') ]);
    });

    execFileSync('xorriso', [ '-osirrox', 'on', '-indev', sourceISO, '-extract_boot_images', join(work, 'boot') ],
        { stdio: 'ignore' });
    const bootImage = readdirSync(join(work, 'boot')).find((file) => file.startsWith('eltorito_img1'));
    if(!bootImage) { throw new Error(`${ sourceISO } has no El Torito boot image`); }
    copyFileSync(join(work, 'boot', bootImage), join(tree, 'padish-boot.img'));

    const iso = join(stateDir, guest.name, 'install.iso');
    execFileSync('xorriso', [ '-as', 'mkisofs', '-quiet', '-iso-level', '2', '-J', '-joliet-long', '-l', '-D', '-N',
        '-relaxed-filenames', '-V', 'PADISH_XP', '-b', 'padish-boot.img', '-no-emul-boot', '-boot-load-size', '4',
        '-hide', 'padish-boot.img', '-hide-joliet', 'padish-boot.img', '-o', iso, tree ]);
    rmSync(work, { recursive: true });
    return iso;
}

const WIN7_DOWNLOADS = [
    'http://download.windowsupdate.com/msdownload/update/software/svpk/2011/02/'
        + 'windows6.1-kb976932-x64_74865ef2562006e51d7f9333b4a8d45b7a749dab.exe',
    'http://download.windowsupdate.com/c/msdownload/update/software/secu/2019/03/'
        + 'windows6.1-kb4490628-x64_d3de52d6987f7c8bdc2c015dca69eac96047c76e.msu',
    'http://download.windowsupdate.com/c/msdownload/update/software/secu/2019/09/'
        + 'windows6.1-kb4474419-v3-x64_b5614c6cea5cb4e198717789633dca16308ef79c.msu',
];
const OPENSSH_WIN7_URL = 'https://github.com/PowerShell/Win32-OpenSSH/releases/download/v8.9.1.0p1-Beta/'
    + 'OpenSSH-Win64.zip';
const OPENSSH_WIN7_SHA256 = 'b3d31939acb93c34236f420a6f1396e7cf2eead7069ef67742857a5a0befb9fc';
const QEMU_GA_WIN7_URL = 'https://fedorapeople.org/groups/virt/virtio-win/direct-downloads/archive-qemu-ga/'
    + 'qemu-ga-win-100.0.0.0-3.el7ev/qemu-ga-x64.msi';
const QEMU_GA_WIN7_SHA256 = 'b5ade8b424a6c18011030ec0b76a870113d9a4747c4abb7182fcf4079b6da5e2';

function getCachedDownload(url : string, check : { sha1 : string } | { sha256 : string }) : string
{
    const path = join(stateDir, 'cache', 'downloads', new URL(url).pathname.split('/').slice(-2).join('-'));
    if(!existsSync(path)) { download(url, path); }

    const actual = 'sha1' in check
        ? execFileSync('shasum', [ '-a', '1', path ], { encoding: 'utf8' }).split(' ')[0]
        : sha256(path);
    if(actual !== ('sha1' in check ? check.sha1 : check.sha256))
    {
        rmSync(path);
        throw new Error(`${ url } does not match its expected hash`);
    }

    return path;
}

// Each Microsoft Update Catalog file name ends in the file's SHA-1.
function getWin7Update(url : string) : string
{
    const sha1 = /_([0-9a-f]{40})\.\w+$/.exec(url)?.[1];
    if(!sha1) { throw new Error(`${ url } has no SHA-1 in its name`); }
    return getCachedDownload(url, { sha1 });
}

export function buildWin7SetupDisc(guest : Guest) : string
{
    const dir = createEmptyDir(join(stateDir, guest.name, 'setup'));
    const padishDir = join(dir, 'padish');
    mkdirSync(join(padishDir, 'updates'), { recursive: true });

    const template = readFileSync(join(scriptDir, 'windows', 'win7', 'autounattend.xml'), 'utf8');
    writeFileSync(join(dir, 'autounattend.xml'), fillTemplate(template, {
        PASSWORD: escapeXML(getOrCreateGuestPassword()),
        COMPUTER_NAME: guest.vmName,
        TIME_ZONE: escapeXML(loadLocalConfig().timeZone),
    }));
    copyFileSync(join(scriptDir, 'windows', 'win7', 'setup.cmd'), join(padishDir, 'setup.cmd'));
    copyFileSync(`${ sshKey }.pub`, join(padishDir, 'authorized_keys'));

    for(const url of WIN7_DOWNLOADS)
    {
        copyFileSync(getWin7Update(url), join(padishDir, 'updates', url.split('/').at(-1) ?? ''));
    }

    const agent = getCachedDownload(QEMU_GA_WIN7_URL, { sha256: QEMU_GA_WIN7_SHA256 });
    copyFileSync(agent, join(padishDir, 'qemu-ga-x64.msi'));
    execFileSync('ditto', [ '-x', '-k', getCachedDownload(OPENSSH_WIN7_URL, { sha256: OPENSSH_WIN7_SHA256 }), dir ]);
    execFileSync('mv', [ join(dir, 'OpenSSH-Win64'), join(padishDir, 'openssh') ]);

    withMountedISO(getGuestToolsISO(), (mount) =>
    {
        const driver = join(mount, 'Drivers', 'vioserial', 'w7', 'amd64');
        execFileSync('ditto', [ driver, join(padishDir, 'drivers', 'vioserial') ]);

        // The driver's publisher certificate, so the guest can trust it before installing.
        const catalog = join(driver, 'vioser.cat');
        const certs = execFileSync('openssl', [ 'pkcs7', '-inform', 'DER', '-in', catalog, '-print_certs' ],
            { encoding: 'utf8' });
        const redHat = certs.split(/\n(?=subject=)/).find((block) => /^subject=.*CN=Red Hat, Inc\./.test(block));
        const pem = /-----BEGIN CERTIFICATE-----[\s\S]+?-----END CERTIFICATE-----/.exec(redHat ?? '')?.[0];
        if(!pem) { throw new Error('No Red Hat certificate in the virtio serial driver catalog'); }
        writeFileSync(join(padishDir, 'redhat.cer'), `${ pem }\n`);
    });

    const iso = join(stateDir, guest.name, 'setup.iso');
    buildISO(dir, 'PADISHSETUP', iso);
    rmSync(dir, { recursive: true });
    return iso;
}

interface ToolDownload
{
    // The archive's name in the guest's C:\tools.
    file : string;
    url : string;
    sha256 : string;
}

const WIN7_CMAKE : ToolDownload = {
    file: 'cmake.zip',
    url: 'https://github.com/Kitware/CMake/releases/download/v4.2.8/cmake-4.2.8-windows-x86_64.zip',
    sha256: 'd33720a4e03114ae7c964c184e88f68a640be419f973bf4fb685f0900d1864ee',
};

const WIN7_TOOLS : ToolDownload[] = [
    WIN7_CMAKE,
    {
        file: 'mingw64.tar.zst',
        url: 'https://github.com/redpanda-cpp/mingw-lite/releases/download/16.2.0-r1/mingw64-msvcrt-16.2.0-r1.tar.zst',
        sha256: '384dc4a6fa5b1c42f08d6683a226568fcb39ea0ff9783e70ff2863cb65b3d30f',
    },
    {
        file: 'ninja.zip',
        url: 'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip',
        sha256: '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65',
    },
];

export interface GuestFile
{
    file : string;
    path : string;
}

// CMake 4.2.8 is the last release that runs on Windows 7. The guest can't be trusted to reach GitHub, so the archives
// are downloaded here. PowerShell 2.0 can't unpack them, so cmake.exe also goes in on its own as unpack-cmake.exe.
// Windows 7 doesn't trust the CAs GitHub uses now, so the Mac's root certificates go in as roots.pem for FetchContent.
export function getWin7ProvisionFiles() : GuestFile[]
{
    const archives = WIN7_TOOLS.map((tool) => ({
        file: tool.file,
        path: getCachedDownload(tool.url, { sha256: tool.sha256 }),
    }));

    const unpacker = join(stateDir, 'cache', 'unpack-cmake.exe');
    if(!existsSync(unpacker))
    {
        const cmakeZip = getCachedDownload(WIN7_CMAKE.url, { sha256: WIN7_CMAKE.sha256 });
        execFileSync('sh', [ '-c', 'unzip -p "$1" "*/bin/cmake.exe" > "$2.part" && mv "$2.part" "$2"', 'sh',
            cmakeZip, unpacker ]);
    }

    const roots = join(stateDir, 'cache', 'roots.pem');
    writeFileSync(roots, execFileSync('security',
        [ 'find-certificate', '-a', '-p', '/System/Library/Keychains/SystemRootCertificates.keychain' ]));

    return [ { file: 'unpack-cmake.exe', path: unpacker }, { file: 'roots.pem', path: roots }, ...archives ];
}

export function removeSetupMedia(guest : Guest) : void
{
    rmSync(join(stateDir, guest.name), { recursive: true, force: true });
}

//----------------------------------------------------------------------------------------------------------------------
