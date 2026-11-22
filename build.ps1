param(
    [string]$ToolchainBin
)

$ErrorActionPreference = 'Stop'

if (-not $ToolchainBin) {
    $compiler = Get-Command g++.exe -ErrorAction SilentlyContinue
    if ($compiler) {
        $ToolchainBin = Split-Path $compiler.Source
    } else {
        $ToolchainBin = 'C:\msys64\mingw64\bin'
    }
}
$ToolchainBin = (Resolve-Path -LiteralPath $ToolchainBin).Path
$toolchainRoot = Split-Path $ToolchainBin
$compilerPath = Join-Path $ToolchainBin 'g++.exe'
$includePath = Join-Path $toolchainRoot 'include'
foreach ($required in @($compilerPath, "$ToolchainBin/mingw32-make.exe", "$includePath/SDL2/SDL.h", "$includePath/tinyxml2.h")) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Missing $required. Install the matching MSYS2 build dependencies from README.md."
    }
}

$buildPath = Join-Path $PSScriptRoot 'build'
$cmakeBuildPath = Join-Path $buildPath 'cmake-windows'
$executable = Join-Path $buildPath 'dungeon-maintenance.exe'
$previousPath = $env:PATH
try {
    $env:PATH = "$ToolchainBin;$previousPath"
    & cmake -S $PSScriptRoot -B $cmakeBuildPath -G 'MinGW Makefiles' `
        "-DCMAKE_CXX_COMPILER=$compilerPath" "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$buildPath" -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed with exit code $LASTEXITCODE." }

    & cmake --build $cmakeBuildPath --parallel
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed with exit code $LASTEXITCODE." }

    Copy-Item -LiteralPath "$PSScriptRoot/data" -Destination $buildPath -Recurse -Force
    foreach ($dll in @('SDL2.dll', 'libtinyxml2.dll', 'libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')) {
        Copy-Item -LiteralPath (Join-Path $ToolchainBin $dll) -Destination $buildPath -Force
    }
} finally {
    $env:PATH = $previousPath
}
Write-Host "Built successfully: $executable"
Write-Host 'Run .\build\dungeon-maintenance.exe, or double-click it in File Explorer.'
