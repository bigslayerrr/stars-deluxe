# package-launcher.ps1: the Stars Deluxe Launcher (launcher/, WPF, .NET 8) as
# dist/StarsDeluxeLauncher.zip (git-ignored). Self-contained, so players need no .NET runtime.
# The zip holds one folder, "Stars Deluxe", with the launcher in it: it installs the game into
# a game\ folder beside itself, so it should not run loose from Downloads.
# The name must not look like a game build: the launcher installs StarsDeluxe-<version>-windows.zip.
$ErrorActionPreference = "Stop"
$R = Split-Path -Parent $PSScriptRoot
Set-Location $R
$Stage = "dist/launcher-stage"
$Zip = "dist/StarsDeluxeLauncher.zip"

Remove-Item -Recurse -Force $Stage, $Zip -ErrorAction SilentlyContinue
dotnet publish launcher/StarsLauncher.csproj -c Release -r win-x64 --self-contained true `
    -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true `
    -p:EnableCompressionInSingleFile=true -p:DebugType=none -o "$Stage/Stars Deluxe"
if ($LASTEXITCODE -ne 0) { Write-Error "package-launcher: dotnet publish failed"; exit 1 }

Compress-Archive -Path "$Stage/Stars Deluxe" -DestinationPath $Zip
Remove-Item -Recurse -Force $Stage
Get-Item $Zip | ForEach-Object { "{0} ({1:N1} MB)" -f $_.FullName, ($_.Length / 1MB) }
