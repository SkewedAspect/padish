# Releasing padish

The scripts in `scripts/release` build padish for each platform and pack it into `build/release`, the same way on a
developer's Mac as in CI. Everyday builds and tests are in [building.md](building.md).

## Prerequisites

- Node 24 or newer, which runs the scripts.
- The .NET SDK, version 8, 9 or 10, for vpk, Velopack's packaging tool; vpk 1.2.161 runs on no other. Homebrew's
  `dotnet@10` formula works, and so does Microsoft's `dotnet-install.sh` into `~/.dotnet`, which needs no admin rights;
  the scripts find it there.
- Docker, for the Windows and Linux builds.
- mksquashfs, for the AppImage: `brew install squashfs`, or `squashfs-tools` on Linux.
- macOS with the Xcode command line tools, for the Mac release.

The scripts run vpk at the version pinned in `.config/dotnet-tools.json`, fetching it with `dotnet tool restore`.
Velopack wants vpk at the same version as its library, so the scripts stop if the pin and the library in
`cmake/dependencies.cmake` differ; change both together.

## What each script makes

```sh
node scripts/release/macos.ts
node scripts/release/windows.ts
node scripts/release/linux.ts
```

| Script | Builds | Packs into `build/release` |
|--------|--------|----------------------------|
| `macos.ts` | The universal app, with the `macos-release` preset | `padish-<version>-macos.dmg`; Velopack's update packages and portable zip in `velopack/osx` |
| `windows.ts` | x64 and ARM64 with the updater, Windows 7 and XP without, in the image from `scripts/cross` | Velopack's `Setup.exe`, portable zip and update packages in `velopack/win-x64` and `velopack/win-arm64`; `padish-<version>-windows7-x64.zip` and `padish-<version>-windowsxp-x86.zip` |
| `linux.ts` | The `linux-release` preset, in the Ubuntu 22.04 image from `scripts/linux` | `padish-<version>-linux-x64.tar.gz`; Velopack's AppImage and update packages in `velopack/linux-x64` |

The version comes from `project()` in `CMakeLists.txt`. Every download holds padish, its fonts, the licence and the
third-party notices; `build/release/stage` keeps what went into them.

The Linux binary is built against Ubuntu 22.04's glibc 2.35 and carries its own copy of the C++ runtime, so it runs on
any distribution with that glibc or newer and GTK 3.

## Docker on another machine

The Windows and Linux builds send their source into the container and get the results back as tar streams, with no
bind mount, so Docker can run on another machine. An ARM Mac emulates the x86_64 toolchains, and a first Linux build
takes about 20 minutes that way; an x86_64 machine is much faster. Point a Docker context at it:

```sh
docker context create buildhost --docker host=ssh://you@buildhost
docker context use buildhost
```

or set `DOCKER_HOST=ssh://you@buildhost` for one run. Each script keeps its build folders in a volume on the Docker
host, `padish-windows-build` or `padish-linux-build`, so later builds only recompile what changed. Remove the volume
with `docker volume rm` to build from scratch.

## Update deltas

Before packing, each script downloads its channel's latest release from GitHub, so vpk can make a delta package that
updates from it. While the repository is private that needs `GITHUB_TOKEN`. Without one, the script says it couldn't
download the release and packs without a delta, which only makes that update a full download. With a token, a failed
download stops the script.

## macOS signing

Signing and notarization happen in CI only. Without signing settings, `macos.ts` signs the app ad hoc: that needs no
certificate, and still applies the hardened runtime and the entitlements, so they can be tested on a developer's Mac.
An ad hoc copy won't open on another Mac without Gatekeeper's warning.

`resources/macos/padish.entitlements` grants `com.apple.security.cs.allow-jit`. The hardened runtime, which
notarization requires, otherwise refuses the executable memory PCRE2's JIT compiles searches into, and every search
falls back to PCRE2's slower interpreter. `macos.ts` stops if the signed app lacks it.

Three settings switch on real signing:

| Variable | Meaning |
|----------|---------|
| `PADISH_SIGN_IDENTITY` | The Developer ID Application identity that signs the app and the disk image |
| `PADISH_NOTARY_PROFILE` | A notarytool profile; with it, the app and disk image are notarized and stapled |
| `PADISH_KEYCHAIN` | The keychain holding both |

In CI, `scripts/release/ciKeychain.ts` sets them from five secrets, the same ones GitLab Buddy signs with:

| Secret | Value |
|--------|-------|
| `CSC_LINK` | The Developer ID Application certificate and its private key, exported as a `.p12`: base64-encoded, or a path to the file |
| `CSC_KEY_PASSWORD` | The `.p12`'s password |
| `APPLE_API_KEY` | The App Store Connect API key, `AuthKey_XXXXXXXXXX.p8`: its contents, or a path to it |
| `APPLE_API_KEY_ID` | The key's ID |
| `APPLE_API_ISSUER` | The key's Issuer ID |

It puts the certificate in a keychain of its own and stores the API key in that keychain as a notarytool profile. The
same script can sign on a developer's Mac when CI won't do: with the five values in the environment,
`eval "$(node scripts/release/ciKeychain.ts)"` sets up the keychain for one shell, and
`node scripts/release/ciKeychain.ts --delete` removes it afterwards.
