# padish VMs

`vm.ts` creates and runs UTM virtual machines on an Apple Silicon Mac for building and testing padish on Linux and on
Windows XP through 11. Every step, from installing a guest to building in it, is a command, so a person or an agent
can drive every guest the same way:

```sh
node scripts/vm/vm.ts <command> [args]
```

## Setup

1. Install the tools. Node 24 or newer runs `vm.ts` directly.

   ```sh
   brew install --cask utm
   brew install xorriso zstd
   ```

2. Make the SSH key the guests trust:

   ```sh
   ssh-keygen -t ed25519 -N '' -f ~/.ssh/padish_vm
   ```

3. Copy `vm.local.example.json` to `vm.local.json` (gitignored) and set `media` to your own Windows install ISOs, one
   per guest. The Windows 11 ARM ISO comes from Microsoft's download page. `timeZone` takes a Windows time zone
   name. The XP guest only accepts the five listed in `XP_TIME_ZONE_INDEXES` in `media.ts`.

4. Windows 10 needs your product key in the Keychain:

   ```sh
   security add-generic-password -s padish-vm -a win10-product-key -w '<key>'
   ```

   XP uses the key from the answer file already on your XP disc. Windows 11 installs with Microsoft's generic key
   and Windows 7 without one; both stay unactivated.

## Commands

| Command | What it does |
|---------|--------------|
| `list` | Every guest, its state, its QEMU priority and whether it answers |
| `create <guest>` | Create, install and boot a guest, and wait until it answers |
| `delete <guest>` | Delete a guest, its disk and any generated install discs |
| `start <guest>` | Start a guest |
| `stop <guest> [--force]` | Ask the guest to shut down, or with `--force`, power it off |
| `ssh <guest> [command...]` | Run a command (or a shell) over SSH; exits with its exit code |
| `exec <guest> <program> [args...]` | Run a program through the QEMU guest agent; exits with its exit code |
| `push <guest> <local> <remote>` | Copy into the guest (`scp -r`; one file through the guest agent on xp and win7) |
| `pull <guest> <remote> <local>` | Copy out of the guest (`scp -r`; one file through the guest agent on xp and win7) |
| `screenshot <guest> [file.png]` | Save the guest's display |
| `keys <guest> <text>` | Type text into the guest; `"\n"` is Return |
| `snapshot <guest> list` | List snapshots |
| `snapshot <guest> create <name>` | Take a snapshot |
| `snapshot <guest> restore <name>` | Go back to a snapshot |
| `provision <guest>` | Install padish's build tools (ubuntu, win11, win10) |
| `sync <guest>` | Replace `~/padish` in the guest with this working tree, minus ignored files |
| `build <guest>` | `sync`, then configure, build and test in `~/padish-build` |
| `ssh-config` | Print the path of the generated `ssh_config` |

## Guests

| Guest | OS | Arch | Speed | Access | SSH port | Toolchain |
|-------|----|------|-------|--------|----------|-----------|
| `ubuntu` | Ubuntu 26.04 | arm64 | native | SSH, bash | 2226 | distro GCC, plus the Windows 7 and XP cross compilers |
| `win11` | Windows 11 ARM | arm64 | native | SSH, PowerShell | 2211 | llvm-mingw (clang), CMake, Ninja |
| `win10` | Windows 10 | x64 | emulated, slow | SSH, PowerShell | 2210 | llvm-mingw (clang), CMake, Ninja |
| `win7` | Windows 7 SP1 | x64 | emulated | SSH, PowerShell | 2207 | none; test only |
| `xp` | Windows XP SP3 | x86 (32-bit) | emulated | QEMU guest agent | none | none; test only |

The SSH ports listen on 127.0.0.1 only. Each guest has a user `dev`. On Ubuntu `dev` logs in with the key only and has
passwordless sudo. The Windows guests log `dev` in with the key over SSH. For the console, the password is generated
once and kept in the Keychain (service `padish-vm`, account `dev`):

```sh
security find-generic-password -s padish-vm -a dev -w
```

`provision` on win11 and win10 downloads its tools in the guest and checks each against a pinned SHA-256. Exact
versions and URLs are in `provision/`.

## Building in a guest

```sh
node scripts/vm/vm.ts create win11
node scripts/vm/vm.ts provision win11
node scripts/vm/vm.ts build win11
```

`create` installs unattended and returns once the guest answers over SSH (or, for XP, through the guest agent). The
emulated Windows guests take one to several hours. `create` gives up after 90 minutes on a native guest and 10 hours on
an emulated one.

`build` copies the working tree, including uncommitted changes and untracked files but not ignored ones, to
`~/padish`. It then runs a Release configure with Ninja, the build and `ctest` in `~/padish-build`. Run `sync` alone to
copy the tree without building.

To use plain `ssh` or `scp`, point them at the generated config. Hosts are named `padish-<guest>`:

```sh
ssh -F "$(node scripts/vm/vm.ts ssh-config)" padish-win11
```

## Windows 7 and XP

padish isn't built on Windows 7 or XP, so `provision`, `sync` and `build` don't work on win7 and xp. `provision ubuntu`
installs two mingw-lite builds of GCC 16, each with a CMake toolchain file:

| Target | Toolchain file | Compiler | `_WIN32_WINNT` |
|--------|----------------|----------|----------------|
| Windows 7 | `/opt/mingw-win7/toolchain.cmake` | x86_64, msvcrt | `0x0601` |
| Windows XP | `/opt/mingw-xp/toolchain.cmake` | i686, msvcrt | `0x0501` |

mingw-lite's headers default to the Windows 10 API level, so the toolchain files set `_WIN32_WINNT` to the target's.

Binaries are cross-compiled in the ubuntu guest and copied to the test guest to run. `push` and `pull` go through the
guest agent on both and copy one file per call: XP has no SSH server, and Windows 7's `sftp-server` never answers, so
`scp` hangs there. Give the guest side as a full Windows path, and give `pull` a local file name. On win7, `ssh` runs
programs; on XP, `exec` does.

```sh
node scripts/vm/vm.ts sync ubuntu
node scripts/vm/vm.ts ssh ubuntu 'cmake -S padish -B padish-xp -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=/opt/mingw-xp/toolchain.cmake && cmake --build padish-xp'

mkdir -p xp-out
node scripts/vm/vm.ts pull ubuntu padish-xp/padishTests.exe xp-out/
node scripts/vm/vm.ts push xp xp-out/padishTests.exe 'C:\padish\padishTests.exe'
node scripts/vm/vm.ts exec xp 'C:\padish\padishTests.exe'
```

`padish-xp` and `xp-out` are example names. `C:\padish` exists on both test guests from their install. For Windows 7,
use `/opt/mingw-win7/toolchain.cmake`, then `push win7` and `ssh win7 'C:\padish\padishTests.exe'`.

## Files and state

State lives outside the repo, in `~/Library/Application Support/padish-vm`:

- `cache/`: downloads (the Ubuntu cloud image, UTM guest tools, Windows 7 updates)
- `<guest>/`: generated install discs. They contain the guest password, so `create` deletes them once the guest is
  installed, and `delete` removes any that are left.
- `ssh_config` and `known_hosts`
- `screens/`: screenshots saved without a file name

## Troubleshooting

### Commands time out with "UTM did not answer"

UTM is showing a dialog, and every scripted call waits until someone dismisses it. Check UTM's window.

### A guest is very slow

macOS throttles a QEMU process that has no display (App Nap), so every guest has one. `list` shows the QEMU process
priority of each running guest: 31 is normal, 4 means macOS is throttling it.

### "Press any key to boot from CD or DVD"

UEFI firmware shows this prompt before the Windows 10 and 11 installers. `create` presses Space once a second for the
first 30 seconds after starting the VM to get past it.
