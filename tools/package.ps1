# Builds Bajo Studio and packs it for other Windows PCs:
#   dist\BajoStudio-portable.zip  - unzip anywhere and run bajo-studio.exe
#   dist\BajoStudio\install.ps1   - inside the zip: installs for the current user (no admin)
# Usage: powershell -ExecutionPolicy Bypass -File tools\package.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root 'dist'
$app = Join-Path $dist 'BajoStudio'

& (Join-Path $PSScriptRoot 'build.ps1')

if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory -Force $app | Out-Null
Copy-Item (Join-Path $root 'bajo-studio.exe') $app

# The exe links the Visual C++ runtime; ship it app-local so PCs without the
# VC++ redistributable can run it (the file comes from Visual Studio's Redist folder).
$crt = Get-ChildItem 'C:\Program Files (x86)\Microsoft Visual Studio\*\*\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT\vcruntime140.dll' -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1
if ($crt) { Copy-Item $crt.FullName $app } else { Write-Warning 'vcruntime140.dll not found: the zip will need the VC++ redistributable' }

@'
# Installs Bajo Studio for this user (no administrator rights needed).
$ErrorActionPreference = 'Stop'
$src = $PSScriptRoot
$dest = Join-Path $env:LOCALAPPDATA 'Programs\BajoStudio'
New-Item -ItemType Directory -Force $dest | Out-Null
Copy-Item (Join-Path $src '*') $dest -Recurse -Force -Exclude 'install.ps1'
$menu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut((Join-Path $menu 'Bajo Studio.lnk'))
$lnk.TargetPath = Join-Path $dest 'bajo-studio.exe'
$lnk.WorkingDirectory = $dest
$lnk.Save()
Write-Host "Bajo Studio is installed in $dest. You will find it in the Start menu."
Write-Host "To uninstall it, run $dest\uninstall.ps1"
'@ | Set-Content -Encoding utf8 (Join-Path $app 'install.ps1')

@'
# Uninstalls Bajo Studio for this user. Preferences (%APPDATA%\BajoStudio) are kept.
$dest = Join-Path $env:LOCALAPPDATA 'Programs\BajoStudio'
Remove-Item (Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Bajo Studio.lnk') -ErrorAction SilentlyContinue
Set-Location $env:TEMP
Remove-Item -Recurse -Force $dest
Write-Host 'Bajo Studio was uninstalled.'
'@ | Set-Content -Encoding utf8 (Join-Path $app 'uninstall.ps1')

@'
Bajo Studio
===========
Portable: run bajo-studio.exe from this folder.
Install: right-click install.ps1 > "Run with PowerShell".
Options: bajo-studio.exe [4|5|6] [scales|groove|blues|walking|slap|ear|tuner]
Preferences are saved in %APPDATA%\BajoStudio\prefs.json.
'@ | Set-Content -Encoding utf8 (Join-Path $app 'README.txt')

Compress-Archive -Path $app -DestinationPath (Join-Path $dist 'BajoStudio-portable.zip')
Get-ChildItem $dist -Recurse | Select-Object FullName, Length
