param(
    [ValidateSet("debug", "release")]
    [string]$Config = "debug",
    [switch]$Test
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

cmake --preset $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build --preset $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($Test) {
    ctest --preset $Config
    exit $LASTEXITCODE
}
