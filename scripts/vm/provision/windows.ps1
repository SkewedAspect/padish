#-----------------------------------------------------------------------------------------------------------------------
# Windows build tools for padish
#
# Tools go in C:\tools and on the machine PATH. Each archive is checked against the SHA-256 its release publishes.
#-----------------------------------------------------------------------------------------------------------------------

param([ Parameter(Mandatory) ][ ValidateSet('arm64', 'x64') ] [string] $Arch)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$tools = @(
    @{
        Name = 'llvm-mingw'
        Bin = 'bin'
        arm64 = @(
            'https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-aarch64.zip',
            'c7f56de1d7aca15196c19083a799205390397b8b87a825aec3485e1e4f3c2cdd')
        x64 = @('https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-x86_64.zip',
            '4d002e330a0f703625aa5ccbc37e96f8f824413e163bfc7336774aabd2c3a412')
    },
    @{
        Name = 'cmake'
        Bin = 'bin'
        arm64 = @('https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-arm64.zip',
            '6782f11382941bb85c406eb3bd32a702222d8956535ae9cec5ee77395be2cc78')
        x64 = @('https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip',
            'bfe6eadb245dc8213e0d3feea316b520cb2aae92f5667ffd76059ba6b05c430c')
    },
    @{
        Name = 'ninja'
        Bin = ''
        arm64 = @('https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-winarm64.zip',
            'e52f0bdef9dfb1003229dbd6508a508c4073fd017247002adc66e5e806cb0391')
        x64 = @('https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip',
            '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65')
    }
)

New-Item -ItemType Directory -Force C:\tools | Out-Null
$path = [Environment]::GetEnvironmentVariable('Path', 'Machine') -split ';' |
    Where-Object { $_ -and $_ -notlike 'C:\tools\*' }

foreach($tool in $tools)
{
    $url, $sha256 = $tool[$Arch]
    $dest = "C:\tools\$($tool.Name)"
    $zip = "$env:TEMP\$($tool.Name).zip"

    Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing
    if((Get-FileHash -Algorithm SHA256 $zip).Hash -ne $sha256) { throw "$url does not match its SHA-256" }

    Remove-Item -Recurse -Force $dest -ErrorAction SilentlyContinue
    Expand-Archive $zip "$dest.tmp" -Force
    Remove-Item $zip

    # Most archives wrap everything in one versioned folder.
    $inner = Get-ChildItem "$dest.tmp"
    if($inner.Count -eq 1 -and $inner[0].PSIsContainer)
    {
        Move-Item $inner[0].FullName $dest
        Remove-Item "$dest.tmp"
    }
    else { Move-Item "$dest.tmp" $dest }

    $path += (Join-Path $dest $tool.Bin).TrimEnd('\')
}

[Environment]::SetEnvironmentVariable('Path', ($path -join ';'), 'Machine')
$env:Path = $path -join ';'

cmake --version | Select-Object -First 1
clang++ --version | Select-Object -First 1

#-----------------------------------------------------------------------------------------------------------------------
