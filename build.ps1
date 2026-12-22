param(
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo', 'MinSizeRel')]
    [string]$Configuration = 'Debug'
)

Set-Location $PSScriptRoot

# Visual Studio supports multiple configurations in one build directory.
$BuildDirectory = 'build/windows'
cmake -S . -B $BuildDirectory -G 'Visual Studio 18 2026' -A x64
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $BuildDirectory --config $Configuration
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
