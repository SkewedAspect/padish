#-----------------------------------------------------------------------------------------------------------------------
# Windows 7 build tools for padish
#
# vm.ts copies the tool archives to C:\tools from the Mac first, with a lone cmake.exe to unpack them, since PowerShell
# 2.0 can't. This unpacks them, puts them on the machine PATH and adds the Mac's root certificates to the machine's
# trusted roots.
#-----------------------------------------------------------------------------------------------------------------------

$ErrorActionPreference = 'Stop'

# PowerShell 2.0 exits a -File script with 0 even when an error stopped it.
trap { $_; exit 1 }

Set-Location C:\tools

function Expand-Tool($archive)
{
    & C:\tools\unpack-cmake.exe -E tar xf $archive
    if($LASTEXITCODE -ne 0) { throw "Unpacking $archive failed" }
    Remove-Item $archive
}

Remove-Item -Recurse -Force cmake, cmake-*-windows-x86_64, mingw64, mingw64-*, ninja -ErrorAction SilentlyContinue

Expand-Tool C:\tools\cmake.zip
Get-Item cmake-*-windows-x86_64 | Rename-Item -NewName cmake
Expand-Tool C:\tools\mingw64.tar.zst
Get-Item mingw64-* | Rename-Item -NewName mingw64
New-Item -ItemType Directory ninja | Out-Null
Push-Location ninja
Expand-Tool C:\tools\ninja.zip
Pop-Location
Remove-Item unpack-cmake.exe

$store = New-Object Security.Cryptography.X509Certificates.X509Store 'Root', 'LocalMachine'
$store.Open('ReadWrite')
$pem = [IO.File]::ReadAllText('C:\tools\roots.pem')
foreach($match in [regex]::Matches($pem, '-----BEGIN CERTIFICATE-----([^-]+)-----END CERTIFICATE-----'))
{
    $der = [Convert]::FromBase64String($match.Groups[1].Value)
    $store.Add((New-Object Security.Cryptography.X509Certificates.X509Certificate2 -ArgumentList (, $der)))
}
$store.Close()
Remove-Item roots.pem

$tools = 'C:\tools\cmake\bin', 'C:\tools\mingw64\bin', 'C:\tools\ninja'
$path = [Environment]::GetEnvironmentVariable('Path', 'Machine') -split ';' |
    Where-Object { $_ -and $_ -notlike 'C:\tools\*' }
[Environment]::SetEnvironmentVariable('Path', (($path + $tools) -join ';'), 'Machine')
$env:Path = ($path + $tools) -join ';'

cmake --version | Select-Object -First 1
g++ --version | Select-Object -First 1
ninja --version

#-----------------------------------------------------------------------------------------------------------------------
