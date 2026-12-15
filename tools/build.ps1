[CmdletBinding()]
param(
    [switch]$Reexport,
    [switch]$Hunters,
    [switch]$Station,
    [switch]$Offline,
    [switch]$ConfigureOnly,
    [switch]$Headless,
    [string[]]$Targets = @('undertow_client','undertow_server','undertow_agent'),
    [ValidateRange(1,16)][int]$Jobs = 5
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$pin = 'd07e37a8b507a250a09696253b41e1a82df0240e'
$tools = Join-Path $root 'out\tools'
$cache = Join-Path $tools 'downloads'
$pkg = Join-Path $tools "vcpkg-$pin"
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $vswhere)) { throw 'Install Visual Studio 2022 with Desktop development with C++.' }
$vs = & $vswhere -version '[17.0,18.0)' -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath
if (!$vs) { throw 'Visual Studio 2022 C++ tools and CMake are required.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
# Some process hosts omit the standard Windows locations.
$env:ProgramFiles=[Environment]::GetFolderPath('ProgramFiles')
${env:ProgramFiles(x86)}=[Environment]::GetFolderPath('ProgramFilesX86')
$env:ProgramW6432=$env:ProgramFiles
$env:PROCESSOR_ARCHITECTURE='AMD64'
$env:NUMBER_OF_PROCESSORS=[Environment]::ProcessorCount
$env:ProgramData=[Environment]::GetFolderPath('CommonApplicationData')
$env:SystemDrive=[IO.Path]::GetPathRoot($env:SystemRoot).TrimEnd('\')
$env:windir=$env:SystemRoot
$env:VCPKG_ROOT=$pkg
$env:VCPKG_VISUAL_STUDIO_PATH=$vs
$env:VCPKG_DISABLE_METRICS='1'
$env:VCPKG_MAX_CONCURRENCY=$Jobs
$binaryCache = if ($env:UNDERTOW_CACHE) { [IO.Path]::GetFullPath($env:UNDERTOW_CACHE) } else { Join-Path $root 'out\pkg-cache' }
$env:VCPKG_BINARY_SOURCES="clear;files,$binaryCache,readwrite"
function Confirm-ExitCode([string]$operation) {
    if ($LASTEXITCODE -ne 0) { throw "$operation failed ($LASTEXITCODE)" }
}
function Expand-Dependency([string]$filename,[string]$url,[string]$digest,[string]$dir) {
    $path = Join-Path $cache $filename
    if (!(Test-Path -LiteralPath $path) -or (Get-FileHash -LiteralPath $path).Hash -ne $digest) {
        if ($Offline) { throw "Offline dependency not available: $filename" }
        & curl.exe -fLsS --retry 3 --max-time 300 $url -o $path
        Confirm-ExitCode "Downloading $filename"
    }
    if ((Get-FileHash -LiteralPath $path).Hash -ne $digest) { throw "Hash mismatch for $filename" }
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    & tar.exe -xf $path -C $dir
    Confirm-ExitCode "Unpacking $filename"
}
Push-Location -LiteralPath $root
try {
    New-Item -ItemType Directory -Force -Path $cache,$binaryCache,'out/bin/data','out/logs' | Out-Null
    if (!(Test-Path -LiteralPath "$pkg\vcpkg.exe")) {
        if ($Offline) { throw 'vcpkg must be bootstrapped online first.' }
        Expand-Dependency 'vcpkg.zip' "https://codeload.github.com/microsoft/vcpkg/zip/$pin" 'B0C08171A1548713E74A9CA1297DAB8F0E6084EF4E3BD9585CBB4F7A1DB53314' $tools
        & "$pkg\bootstrap-vcpkg.bat" -disableMetrics
        Confirm-ExitCode 'Starting vcpkg'
    }
    if (!$Headless -and !(Test-Path -LiteralPath "$tools\dxc\bin\x64\dxc.exe")) {
        Expand-Dependency 'dxc.zip' 'https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/dxc_2026_11_26.zip' 'c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113' "$tools\dxc"
    }
    if (!$Offline) {
        # Avoid MSVC object paths over the Windows limit under long checkout names.
        $install = @('install','--triplet=x64-undertow','--host-triplet=x64-undertow',
            "--overlay-triplets=$root\cmake\triplets","--overlay-ports=$root\cmake\ports","--x-install-root=$root\out\installed",
            "--x-buildtrees-root=$root\out\bt","--x-packages-root=$root\out\pkg",'--disable-metrics')
        & "$pkg\vcpkg.exe" @install
        Confirm-ExitCode 'Installing engine dependencies'
    }
    if (([int]$Hunters.IsPresent + [int]$Station.IsPresent + [int]$Reexport.IsPresent) -gt 1) {
        throw 'Choose one Blender export type. Use -Reexport, -Hunters or -Station.'
    }
    if ($Reexport -or $Hunters -or $Station -or !(Test-Path -LiteralPath 'content/tide-station.glb') -or !(Test-Path -LiteralPath 'content/hunters.glb') -or !(Test-Path -LiteralPath 'content/original-hunters.glb') -or !(Test-Path -LiteralPath 'content/wilds.glb')) {
        $blender = $env:BLENDER_EXE
        if (!$blender) {
            $blender = Get-ChildItem -Path "$env:ProgramFiles\Blender Foundation\Blender *\blender.exe" -File |
                Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
        }
        if (!$blender) { throw 'Set BLENDER_EXE to Blender 5.2 or use the pre-exported station.' }
        $artArgs = @()
        if ($Hunters -and (Test-Path -LiteralPath 'content/tide-station.glb')) { $artArgs = @('--','--actors-only') }
        if ($Station -and (Test-Path -LiteralPath 'content/hunters.glb')) { $artArgs = @('--','--station-only') }
        & $blender -b --factory-startup --python-exit-code 1 -P 'content/blender/tide_station.py' @artArgs
        Confirm-ExitCode 'Exporting Tide Station'
        if (!$Station -or !(Test-Path -LiteralPath 'content/original-hunters.glb')) {
            & $blender -b --factory-startup --python-exit-code 1 -P 'content/blender/originals.py'
            Confirm-ExitCode 'Exporting Rook and Sail'
        }
        if (!$Hunters -or !(Test-Path -LiteralPath 'content/wilds.glb')) {
            & $blender -b --factory-startup --python-exit-code 1 -P 'content/blender/wilds.py'
            Confirm-ExitCode 'Exporting the island library'
        }
    }
    $params = @('--no-warn-unused-cli','-S','.', '-B','out/build','-G','Visual Studio 17 2022','-A','x64','-T','v143',
        "-DCMAKE_GENERATOR_INSTANCE=$vs","-DCMAKE_TOOLCHAIN_FILE=$pkg/scripts/buildsystems/vcpkg.cmake",
        "-DVCPKG_INSTALLED_DIR=$root/out/installed", "-DVCPKG_OVERLAY_TRIPLETS=$root/cmake/triplets",
        '-DVCPKG_TARGET_TRIPLET=x64-undertow','-DVCPKG_HOST_TRIPLET=x64-undertow',
        '-DVCPKG_MANIFEST_INSTALL=OFF','-DCMAKE_CONFIGURATION_TYPES=Release')
    if ($Headless) {
        $params += '-DUNDERTOW_HEADLESS=ON'
        if (!$PSBoundParameters.ContainsKey('Targets')) { $Targets = @('undertow_server','undertow_agent') }
    } else { $params += '-DUNDERTOW_HEADLESS=OFF' }
    & $cmake @params
    Confirm-ExitCode 'Configuring Undertow'
    if (!$ConfigureOnly) {
        & $cmake --build out/build --config Release --parallel $Jobs --target @Targets
        Confirm-ExitCode 'Building Undertow'
    }
} finally { Pop-Location }
