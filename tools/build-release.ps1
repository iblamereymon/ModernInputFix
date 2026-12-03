param([ValidateSet('Release','Debug')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
$Project = Split-Path -Parent $PSScriptRoot
$Output = Join-Path $Project ('build/windows-' + $Configuration.ToLower())
cmake -S $Project -B $Output -A Win32 -DMIF_BUILD_ASI=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build $Output --config $Configuration
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --install $Output --config $Configuration --prefix (Join-Path $Output 'package')
exit $LASTEXITCODE
