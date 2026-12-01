//----------------------------------------------------------------------------------------------------------------------
// Guest definitions
//----------------------------------------------------------------------------------------------------------------------

export type GuestShell = 'bash' | 'powershell';

// A guest without an SSH server is reached only through the QEMU guest agent.
export interface SSHAccess
{
    kind : 'ssh';
    port : number;
    shell : GuestShell;

    // Windows 7's sftp-server never answers, so scp hangs there and files go through the guest agent instead.
    files : 'scp' | 'agent';
}

export type GuestAccess = SSHAccess | { kind : 'agent' };

export type GuestInstall =
    | { kind : 'cloudImage' }
    | {
        kind : 'windows';
        unattendArch : 'arm64' | 'amd64';
        imageName : string;

        // A key published by Microsoft for installing an edition without activating it, or the Keychain account
        // holding the user's own key.
        productKey : { generic : string } | { keychainAccount : string };

        // UEFI firmware only boots the install disc after "Press any key to boot from CD or DVD".
        pressKeyToBoot : boolean;
    }
    | { kind : 'windows7' }
    | { kind : 'windowsXP' };

export interface GuestBuild
{
    // Passed to CMake when the guest's default compiler isn't the one to build with.
    compilers ?: { c : string; cxx : string };
}

export interface Guest
{
    name : string;
    vmName : string;
    architecture : 'aarch64' | 'x86_64' | 'i386';
    machine ?: string;
    hypervisor : boolean;
    uefi : boolean;
    tpm : boolean;
    cpuCores : number;
    memoryMiB : number;
    diskMiB : number;
    diskInterface : 'NVMe' | 'VirtIO' | 'IDE';
    removableInterface : 'USB' | 'IDE';

    // Every guest needs a display: macOS App Nap throttles a QEMU process that has none down to a crawl.
    display : string;
    network : string;
    ps2Controller : boolean;
    rtcLocalTime : boolean;
    access : GuestAccess;
    install : GuestInstall;

    // Guests without it don't build padish in the guest.
    build ?: GuestBuild;

    // How `cross` builds padish for the guest on the build host: a toolchain file in scripts/cross/toolchains and any
    // CMake options the target needs.
    cross ?: { toolchain : string; cmakeArgs : string[] };
}

export const guests : Guest[] = [
    {
        name: 'ubuntu',
        vmName: 'padish-ubuntu',
        architecture: 'aarch64',
        hypervisor: true,
        uefi: true,
        tpm: false,
        cpuCores: 4,
        memoryMiB: 8192,
        diskMiB: 65536,
        diskInterface: 'VirtIO',
        removableInterface: 'USB',
        display: 'virtio-gpu-pci',
        network: 'virtio-net-pci',
        ps2Controller: false,
        rtcLocalTime: false,
        access: { kind: 'ssh', port: 2226, shell: 'bash', files: 'scp' },
        install: { kind: 'cloudImage' },
        build: {},
    },
    {
        name: 'win11',
        vmName: 'padish-win11',
        architecture: 'aarch64',
        hypervisor: true,
        uefi: true,
        tpm: true,
        cpuCores: 6,
        memoryMiB: 8192,
        diskMiB: 131072,
        diskInterface: 'NVMe',
        removableInterface: 'USB',
        display: 'virtio-ramfb',
        network: 'virtio-net-pci',
        ps2Controller: false,
        rtcLocalTime: true,
        access: { kind: 'ssh', port: 2211, shell: 'powershell', files: 'scp' },
        install: {
            kind: 'windows',
            unattendArch: 'arm64',
            imageName: 'Windows 11 Pro',
            productKey: { generic: 'VK7JG-NPHTM-C97JM-9MPGT-3V66T' },
            pressKeyToBoot: true,
        },
        cross: { toolchain: 'arm64', cmakeArgs: [] },
        build: { compilers: { c: 'clang', cxx: 'clang++' } },
    },
    {
        name: 'win10',
        vmName: 'padish-win10',
        architecture: 'x86_64',
        machine: 'q35',
        hypervisor: false,
        uefi: true,
        tpm: false,
        cpuCores: 4,
        memoryMiB: 6144,
        diskMiB: 131072,
        diskInterface: 'NVMe',
        removableInterface: 'USB',
        display: 'VGA',
        network: 'virtio-net-pci',
        ps2Controller: false,
        rtcLocalTime: true,
        access: { kind: 'ssh', port: 2210, shell: 'powershell', files: 'scp' },
        install: {
            kind: 'windows',
            unattendArch: 'amd64',
            imageName: 'Windows 10 Pro',
            productKey: { keychainAccount: 'win10-product-key' },
            pressKeyToBoot: true,
        },
        cross: { toolchain: 'x64', cmakeArgs: [] },
        build: { compilers: { c: 'clang', cxx: 'clang++' } },
    },
    {
        name: 'win7',
        vmName: 'padish-win7',
        architecture: 'x86_64',
        machine: 'q35',
        hypervisor: false,
        uefi: false,
        tpm: false,
        cpuCores: 2,
        memoryMiB: 4096,
        diskMiB: 65536,
        diskInterface: 'IDE',
        removableInterface: 'IDE',
        display: 'VGA',
        network: 'e1000',
        ps2Controller: true,
        rtcLocalTime: true,
        access: { kind: 'ssh', port: 2207, shell: 'powershell', files: 'agent' },
        install: { kind: 'windows7' },
        cross: { toolchain: 'win7', cmakeArgs: [] },
    },
    {
        name: 'xp',
        vmName: 'padish-xp',
        architecture: 'i386',
        machine: 'pc',
        hypervisor: false,
        uefi: false,
        tpm: false,
        cpuCores: 2,
        memoryMiB: 1024,
        diskMiB: 20480,
        diskInterface: 'IDE',
        removableInterface: 'IDE',
        display: 'cirrus-vga',
        network: 'rtl8139',
        ps2Controller: true,
        rtcLocalTime: true,
        access: { kind: 'agent' },
        install: { kind: 'windowsXP' },
        cross: { toolchain: 'xp', cmakeArgs: [ '-DPADISH_WX_3_2=ON' ] },
    },
];

export function findGuest(name : string) : Guest
{
    const guest = guests.find((candidate) => candidate.name === name || candidate.vmName === name);
    if(!guest)
    {
        throw new Error(`Unknown guest "${ name }". Guests: ${ guests.map((candidate) => candidate.name).join(', ') }`);
    }

    return guest;
}

//----------------------------------------------------------------------------------------------------------------------
