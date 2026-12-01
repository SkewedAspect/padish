//----------------------------------------------------------------------------------------------------------------------
// padish VM tool
//----------------------------------------------------------------------------------------------------------------------

import { execFileSync, spawnSync } from 'node:child_process';
import { closeSync, existsSync, mkdirSync, openSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { join, resolve, win32 } from 'node:path';

// Models
import type { AsValue } from './applescript.ts';
import type { Guest, GuestBuild, SSHAccess } from './guests.ts';

// Resource Access
import * as utm from './utm.ts';

// Utils
import { asEnum, asFile } from './applescript.ts';
import { findGuest, guests } from './guests.ts';
import { buildUbuntuSeed, buildWin7SetupDisc, buildWindowsSetupDisc, buildXPInstallISO, getUbuntuImage,
    loadLocalConfig, removeSetupMedia, sshKey, stateDir } from './media.ts';

const usage = `Usage: node scripts/vm/vm.ts <command> [args]

  list                              Guests, their state, QEMU priority and whether they answer
  create <guest>                    Create, install and boot a guest until it answers
  delete <guest>                    Delete a guest and its disk
  start <guest> | stop <guest> [--force]
  ssh <guest> [command...]          Run a command (or a shell) over SSH; exits with its exit code
  exec <guest> <program> [args...]  Run a program through the QEMU guest agent; exits with its exit code
  push <guest> <local> <remote>     Copy into the guest (scp -r; one file through the agent on xp, win7)
  pull <guest> <remote> <local>     Copy out of the guest (scp -r; one file through the agent on xp, win7)
  screenshot <guest> [file.png]     Save the guest's display
  keys <guest> <text>               Type text into the guest; "\\n" is Return
  snapshot <guest> list|create <name>|restore <name>
  provision <guest>                 Install padish's build tools (ubuntu, win11, win10)
  sync <guest>                      Replace ~/padish in the guest with this working tree (minus ignored files)
  build <guest>                     sync, then configure, build and test in ~/padish-build
  cross <guest> [cmake args...]     Cross-compile padish for a Windows guest on the build host and fetch its exes
  ssh-config                        Print the ssh_config path, for: ssh -F <path> padish-win11

Guests: ${ guests.map((guest) => guest.name).join(', ') }`;

const sshConfigPath = join(stateDir, 'ssh_config');
const CROSS_IMAGE = 'padish-cross';
const repoRoot = resolve(import.meta.dirname, '..', '..');

function sleep(ms : number) : void
{
    Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms);
}

function getSSHAccess(guest : Guest) : SSHAccess
{
    if(guest.access.kind !== 'ssh')
    {
        throw new Error(`${ guest.name } has no SSH server; use exec, push and pull, which go through the guest agent`);
    }

    return guest.access;
}

function getBuildSettings(guest : Guest) : GuestBuild
{
    if(!guest.build)
    {
        throw new Error(`${ guest.name } doesn't build padish; build it with "vm.ts cross" and push the exe to it`);
    }

    return guest.build;
}

function writeSSHConfig() : void
{
    mkdirSync(stateDir, { recursive: true });
    const hosts = guests.flatMap((guest) => guest.access.kind === 'ssh' ? [ [
        `Host ${ guest.vmName }`,
        '    HostName 127.0.0.1',
        `    Port ${ guest.access.port }`,
        '    User dev',
        `    IdentityFile ${ sshKey }`,
        '    IdentitiesOnly yes',
        `    UserKnownHostsFile "${ join(stateDir, 'known_hosts') }"`,
        '    StrictHostKeyChecking accept-new',
        '    LogLevel ERROR',
    ].join('\n') ] : []);
    writeFileSync(sshConfigPath, `${ hosts.join('\n\n') }\n`);
}

function ssh(guest : Guest, args : string[], quiet = false) : number
{
    getSSHAccess(guest);
    // With a command, stdin is closed: Windows 7's PowerShell 2.0 otherwise waits on it before exiting.
    const options = [
        ...(args.length > 0 ? [ '-n' ] : []),
        ...(quiet ? [ '-o', 'ConnectTimeout=5', '-o', 'BatchMode=yes' ] : []),
    ];
    const result = spawnSync('ssh', [ '-F', sshConfigPath, ...options, guest.vmName, ...args ],
        { stdio: quiet ? 'ignore' : 'inherit' });
    return result.status ?? 255;
}

function exec(guest : Guest, args : string[], quiet = false) : number
{
    return utm.utmctl([ 'exec', guest.vmName, '--cmd', ...args ], quiet);
}

function isAnswering(guest : Guest) : boolean
{
    if(guest.access.kind === 'ssh') { return ssh(guest, [ 'exit' ], true) === 0; }
    return exec(guest, [ 'cmd.exe', '/c', 'exit 0' ], true) === 0;
}

function waitFor(what : string, check : () => boolean, timeoutMinutes : number) : void
{
    const started = Date.now();
    let lastReport = started;
    while(!check())
    {
        const elapsed = Date.now() - started;
        if(elapsed > timeoutMinutes * 60_000)
        {
            throw new Error(`Gave up waiting for ${ what } after ${ timeoutMinutes } min`);
        }
        if(Date.now() - lastReport > 300_000)
        {
            console.log(`Still waiting for ${ what } (${ Math.round(elapsed / 60_000) } min)`);
            lastReport = Date.now();
        }
        sleep(10_000);
    }
}

function waitForStatus(guest : Guest, status : utm.VmStatus, timeoutMinutes : number) : void
{
    waitFor(`${ guest.vmName } to be ${ status }`, () => utm.status(guest.vmName) === status, timeoutMinutes);
}

function getInstallISO(guest : Guest) : string
{
    const iso = loadLocalConfig().media[guest.name];
    if(!iso) { throw new Error(`vm.local.json has no install ISO for ${ guest.name }`); }
    return iso;
}

function buildDrives(guest : Guest) : AsValue[]
{
    const removable = (source : string) : AsValue =>
        ({ 'removable': true, 'interface': asEnum(guest.removableInterface), 'source': asFile(source) });
    const newDisk : AsValue = { 'interface': asEnum(guest.diskInterface), 'guest size': guest.diskMiB };

    switch(guest.install.kind)
    {
        case 'cloudImage':
            return [
                { 'interface': asEnum(guest.diskInterface), 'source': asFile(getUbuntuImage()) },
                removable(buildUbuntuSeed(guest)),
            ];
        case 'windowsXP':
            return [ newDisk, removable(buildXPInstallISO(guest)) ];
        case 'windows7':
            return [ newDisk, removable(getInstallISO(guest)), removable(buildWin7SetupDisc(guest)) ];
        case 'windows':
            return [ newDisk, removable(getInstallISO(guest)), removable(buildWindowsSetupDisc(guest)) ];
    }
}

function buildConfiguration(guest : Guest) : Record<string, AsValue>
{
    const portForwards : AsValue[] = guest.access.kind === 'ssh'
        ? [ {
            'protocol': asEnum('TCP'),
            'host address': '127.0.0.1',
            'host port': guest.access.port,
            'guest port': 22,
        } ]
        : [];

    return {
        'name': guest.vmName,
        'architecture': guest.architecture,
        ...(guest.machine ? { machine: guest.machine } : {}),
        'memory': guest.memoryMiB,
        'cpu cores': guest.cpuCores,
        'hypervisor': guest.hypervisor,
        'uefi': guest.uefi,
        'tpm': guest.tpm,
        'rtc local time': guest.rtcLocalTime,
        'ps2 controller': guest.ps2Controller,
        'drives': buildDrives(guest),
        'displays': [ { hardware: guest.display } ],
        'network interfaces': [
            { 'hardware': guest.network, 'mode': asEnum('emulated'), 'port forwards': portForwards },
        ],
    };
}

function shutDown(guest : Guest) : void
{
    if(guest.access.kind === 'agent') { exec(guest, [ 'shutdown.exe', '-s', '-t', '0' ], true); }
    else if(guest.access.shell === 'bash') { ssh(guest, [ 'sudo', 'poweroff' ], true); }
    else { ssh(guest, [ 'Stop-Computer', '-Force' ], true); }
}

function create(guest : Guest) : void
{
    if(utm.status(guest.vmName) !== 'missing')
    {
        throw new Error(`${ guest.vmName } already exists. Delete it first: node scripts/vm/vm.ts delete ${
            guest.name }`);
    }

    if(guest.access.kind === 'ssh')
    {
        spawnSync('ssh-keygen', [ '-R', `[127.0.0.1]:${ guest.access.port }`, '-f', join(stateDir, 'known_hosts') ],
            { stdio: 'ignore' });
    }

    console.log(`Creating ${ guest.vmName }`);
    utm.create(buildConfiguration(guest));
    if(guest.install.kind === 'cloudImage') { utm.growFirstDrive(guest.vmName, guest.diskMiB); }

    utm.start(guest.vmName);
    if(guest.install.kind === 'windows' && guest.install.pressKeyToBoot)
    {
        for(let second = 0; second < 30; second++)
        {
            sleep(1000);
            utm.keystroke(guest.vmName, ' ');
        }
    }

    console.log(`Installing; this waits until ${ guest.access.kind === 'ssh' ? 'SSH' : 'the guest agent' } answers`);
    waitFor(`${ guest.vmName } to answer`, () => isAnswering(guest), guest.hypervisor ? 90 : 600);
    if(guest.install.kind === 'cloudImage') { ssh(guest, [ 'cloud-init', 'status', '--wait' ]); }

    console.log('Removing the install media');
    shutDown(guest);
    waitForStatus(guest, 'stopped', 15);
    utm.removeRemovableDrives(guest.vmName);
    removeSetupMedia(guest);

    utm.start(guest.vmName);
    waitFor(`${ guest.vmName } to answer`, () => isAnswering(guest), guest.hypervisor ? 10 : 60);
    console.log(`${ guest.vmName } is ready`);
}

function list() : void
{
    for(const guest of guests)
    {
        const status = utm.status(guest.vmName);
        const parts = [ guest.name.padEnd(8), status.padEnd(9) ];
        if(status === 'started')
        {
            const priority = utm.qemuPriority(guest.vmName);
            const throttled = priority !== undefined && priority < 20;
            parts.push(`priority ${ priority ?? '?' }${ throttled ? ' (throttled by macOS)' : '' }`);
            parts.push(isAnswering(guest) ? `${ guest.access.kind } ok` : `${ guest.access.kind } down`);
        }
        console.log(parts.join('  '));
    }
}

function scp(from : string, to : string) : number
{
    return spawnSync('scp', [ '-F', sshConfigPath, '-r', from, to ], { stdio: 'inherit' }).status ?? 1;
}

function usesSCP(guest : Guest) : boolean
{
    return guest.access.kind === 'ssh' && guest.access.files === 'scp';
}

// The guest agent wants a full path. For an SSH guest, a relative one is under the SSH user's home, as it is for scp.
function getAgentPath(guest : Guest, remote : string) : string
{
    if(guest.access.kind !== 'ssh' || win32.isAbsolute(remote)) { return remote; }
    return win32.join('C:\\Users\\dev', remote);
}

function push(guest : Guest, local : string, remote : string) : number
{
    if(usesSCP(guest)) { return scp(local, `${ guest.vmName }:${ remote }`); }
    return utm.utmctl([ 'file', 'push', guest.vmName, getAgentPath(guest, remote) ], false, local);
}

function pull(guest : Guest, remote : string, local : string) : number
{
    if(usesSCP(guest)) { return scp(`${ guest.vmName }:${ remote }`, local); }
    const out = openSync(local, 'w');
    const result = spawnSync('utmctl', [ 'file', 'pull', guest.vmName, getAgentPath(guest, remote) ],
        { stdio: [ 'ignore', out, 'inherit' ] });
    closeSync(out);
    return result.status ?? 1;
}

function provision(guest : Guest) : number
{
    getBuildSettings(guest);
    const access = getSSHAccess(guest);
    const here = import.meta.dirname;
    if(access.shell === 'bash')
    {
        const copied = push(guest, join(here, 'provision', 'ubuntu.sh'), 'padish-provision.sh');
        return copied || ssh(guest, [ 'bash', 'padish-provision.sh' ]);
    }

    const arch = guest.architecture === 'aarch64' ? 'arm64' : 'x64';
    const copied = push(guest, join(here, 'provision', 'windows.ps1'), 'padish-provision.ps1');
    return copied || ssh(guest, [ 'powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass',
        '-File', 'padish-provision.ps1', '-Arch', arch ]);
}

// sshd hands sessions the environment it started with, so tools provisioned after that aren't on its PATH. A
// command that doesn't exist leaves $LASTEXITCODE unset, so errors have to stop the script instead.
function buildPowerShellScript(body : string) : string
{
    return '$ErrorActionPreference = \'Stop\'; '
        + '$env:Path = [Environment]::GetEnvironmentVariable(\'Path\', \'Machine\') + \';\' + $env:Path; '
        + body;
}

// The working tree minus ignored files. tar keeps the Mac's modification times, so an unchanged file doesn't make ninja
// rebuild where it's unpacked.
function packWorkingTree() : string
{
    const listed = execFileSync('git', [ 'ls-files', '-z', '--cached', '--others', '--exclude-standard' ],
        { cwd: repoRoot, encoding: 'utf8' }).split('\0');
    const files = listed.filter((file) => file && existsSync(join(repoRoot, file)));

    const archive = join(stateDir, 'padish.tgz');
    execFileSync('tar', [ '-czf', archive, '--null', '-T', '-' ],
        { cwd: repoRoot, input: files.join('\0'), env: { ...process.env, COPYFILE_DISABLE: '1' } });
    return archive;
}

function sync(guest : Guest) : number
{
    getBuildSettings(guest);
    const access = getSSHAccess(guest);
    const copied = push(guest, packWorkingTree(), 'padish.tgz');
    if(copied !== 0) { return copied; }

    const unpack = access.shell === 'bash'
        ? 'rm -rf padish && mkdir padish && tar -xzf padish.tgz -C padish && rm padish.tgz'
        : buildPowerShellScript('Remove-Item -Recurse -Force padish -ErrorAction SilentlyContinue; '
            + 'New-Item -ItemType Directory padish | Out-Null; '
            + 'Push-Location padish; cmake -E tar xzf ..\\padish.tgz; $code = $LASTEXITCODE; Pop-Location; '
            + 'Remove-Item padish.tgz; exit $code');
    return ssh(guest, [ unpack ]);
}

function build(guest : Guest) : number
{
    const settings = getBuildSettings(guest);
    const access = getSSHAccess(guest);
    const synced = sync(guest);
    if(synced !== 0) { return synced; }

    const compilers = settings.compilers
        ? ` -DCMAKE_C_COMPILER=${ settings.compilers.c } -DCMAKE_CXX_COMPILER=${ settings.compilers.cxx }`
        : '';
    const steps = [
        `cmake -S padish -B padish-build -G Ninja -DCMAKE_BUILD_TYPE=Release${ compilers }`,
        'cmake --build padish-build',
        'ctest --test-dir padish-build --output-on-failure',
    ];
    const script = access.shell === 'bash'
        ? steps.join(' && ')
        : buildPowerShellScript(steps.map((step) => `${ step }; if($LASTEXITCODE) { exit $LASTEXITCODE }`).join('; '));
    return ssh(guest, [ script ]);
}

function shellQuote(arg : string) : string
{
    return `'${ arg.replaceAll('\'', '\'\\\'\'') }'`;
}

// ssh hands the command to the user's login shell, which needn't be a POSIX one.
function runOnBuildHost(host : string, command : string, stdinFile ?: string) : number
{
    const input = stdinFile ? openSync(stdinFile, 'r') : 'ignore';
    const result = spawnSync('ssh', [ '-o', 'BatchMode=yes', host, `sh -c ${ shellQuote(command) }` ],
        { stdio: [ input, 'inherit', 'inherit' ] });
    if(typeof input === 'number') { closeSync(input); }
    return result.status ?? 255;
}

// Each guest has its own source and build folders on the build host, so ninja only rebuilds what changed since that
// guest's last build.
function cross(guest : Guest, cmakeArgs : string[]) : number
{
    if(!guest.cross) { throw new Error(`${ guest.name } isn't a Windows guest, so there's nothing to cross-compile`); }
    const host = loadLocalConfig().buildHost;
    if(!host) { throw new Error('Set buildHost in scripts/vm/vm.local.json to an x86_64 Linux machine with Docker'); }

    // docker build takes its context as a tar on stdin, and reuses cached layers when scripts/cross hasn't changed.
    const context = join(stateDir, 'cross-context.tgz');
    execFileSync('tar', [ '-czf', context, '-C', join(repoRoot, 'scripts', 'cross'), '.' ],
        { env: { ...process.env, COPYFILE_DISABLE: '1' } });
    const imaged = runOnBuildHost(host, `docker build -q -t ${ CROSS_IMAGE } -`, context);
    if(imaged !== 0) { return imaged; }

    const dir = `padish-cross/${ guest.name }`;
    const copied = runOnBuildHost(host, `rm -rf ${ dir }/src && mkdir -p ${ dir }/src && tar -xzf - -C ${ dir }/src`,
        packWorkingTree());
    if(copied !== 0) { return copied; }

    const configure = [ 'cmake', '-S', 'src', '-B', 'build', '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
        `-DCMAKE_TOOLCHAIN_FILE=/opt/toolchains/${ guest.cross.toolchain }.cmake`, ...guest.cross.cmakeArgs,
        ...cmakeArgs ];
    const script = `${ configure.map(shellQuote).join(' ') } && cmake --build build`;
    const built = runOnBuildHost(host, `docker run --rm -u "$(id -u):$(id -g)" -v "$HOME/${ dir }:/work" -w /work `
        + `${ CROSS_IMAGE } sh -c ${ shellQuote(script) }`);
    if(built !== 0) { return built; }

    const out = join(stateDir, 'cross', guest.name);
    rmSync(out, { recursive: true, force: true });
    mkdirSync(out, { recursive: true });
    execFileSync('sh', [ '-c', 'ssh -o BatchMode=yes "$1" "$2" | tar -xf - -C "$3"', 'sh', host,
        `sh -c ${ shellQuote(`cd ${ dir }/build && tar -cf - *.exe`) }`, out ]);

    for(const exe of readdirSync(out)) { console.log(join(out, exe)); }
    console.log(`Run one with: node scripts/vm/vm.ts push ${ guest.name } <exe> 'C:\\padish\\<exe>'`);
    return 0;
}

function snapshot(guest : Guest, args : string[]) : number
{
    const [ action, name ] = args;
    if(action === 'list') { return utm.utmctl([ 'snapshot', 'list', guest.vmName ]); }
    if((action === 'create' || action === 'restore') && name)
    {
        const flag = action === 'create' ? '--name' : '--snapshot';
        return utm.utmctl([ 'snapshot', action, guest.vmName, flag, name ]);
    }

    throw new Error('snapshot takes: list | create <name> | restore <name>');
}

function main(argv : string[]) : number
{
    const [ command, name, ...rest ] = argv;
    writeSSHConfig();

    if(command === 'list') { list(); return 0; }
    if(command === 'ssh-config') { console.log(sshConfigPath); return 0; }
    if(!command || !name) { console.log(usage); return command ? 1 : 0; }

    const guest = findGuest(name);
    switch(command)
    {
        case 'create': create(guest); return 0;
        case 'delete': utm.remove(guest.vmName); removeSetupMedia(guest); return 0;
        case 'start': utm.start(guest.vmName); return 0;
        case 'stop': utm.stop(guest.vmName, rest.includes('--force') ? 'force' : 'request'); return 0;
        case 'ssh': return ssh(guest, rest);
        case 'exec': return exec(guest, rest);
        case 'push': return push(guest, rest[0] ?? '', rest[1] ?? '');
        case 'pull': return pull(guest, rest[0] ?? '', rest[1] ?? '.');
        case 'screenshot':
        {
            const file = rest[0] ?? join(stateDir, 'screens', `${ guest.name }-${ Date.now() }.png`);
            mkdirSync(join(file, '..'), { recursive: true });
            utm.captureScreen(guest.vmName, file);
            console.log(file);
            return 0;
        }
        case 'keys': utm.keystroke(guest.vmName, (rest[0] ?? '').replaceAll('\\n', '\n')); return 0;
        case 'snapshot': return snapshot(guest, rest);
        case 'provision': return provision(guest);
        case 'sync': return sync(guest);
        case 'build': return build(guest);
        case 'cross': return cross(guest, rest);
        default: console.log(usage); return 1;
    }
}

try
{
    process.exitCode = main(process.argv.slice(2));
}
catch(error)
{
    console.error(error instanceof Error ? error.message : error);
    process.exitCode = 1;
}

//----------------------------------------------------------------------------------------------------------------------
