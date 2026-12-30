# Builds Bajo Studio and packs it for other Windows PCs:
#   dist\BajoStudio-portable.zip  - unzip anywhere and run bajo-studio.exe
#   dist\BajoStudio\instalar.ps1  - inside the zip: installs for the current user (no admin)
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
# Instala Bajo Studio para este usuario (no pide permisos de administrador).
$ErrorActionPreference = 'Stop'
$src = $PSScriptRoot
$dest = Join-Path $env:LOCALAPPDATA 'Programs\BajoStudio'
New-Item -ItemType Directory -Force $dest | Out-Null
Copy-Item (Join-Path $src '*') $dest -Recurse -Force -Exclude 'instalar.ps1'
$menu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut((Join-Path $menu 'Bajo Studio.lnk'))
$lnk.TargetPath = Join-Path $dest 'bajo-studio.exe'
$lnk.WorkingDirectory = $dest
$lnk.Save()
Write-Host "Bajo Studio quedo instalado en $dest. Lo encontras en el menu Inicio."
Write-Host "Para desinstalarlo, ejecuta $dest\desinstalar.ps1"
'@ | Set-Content -Encoding utf8 (Join-Path $app 'instalar.ps1')

@'
# Desinstala Bajo Studio de este usuario. Las preferencias (%APPDATA%\BajoStudio) se conservan.
$dest = Join-Path $env:LOCALAPPDATA 'Programs\BajoStudio'
Remove-Item (Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Bajo Studio.lnk') -ErrorAction SilentlyContinue
Set-Location $env:TEMP
Remove-Item -Recurse -Force $dest
Write-Host 'Bajo Studio fue desinstalado.'
'@ | Set-Content -Encoding utf8 (Join-Path $app 'desinstalar.ps1')

@'
Bajo Studio
===========
Portable: ejecuta bajo-studio.exe desde esta carpeta.
Instalar: clic derecho en instalar.ps1 > "Ejecutar con PowerShell".
Opciones al abrir: bajo-studio.exe [4|5|6] [groove|blues|slap|oido]
Las preferencias se guardan en %APPDATA%\BajoStudio\prefs.json.
'@ | Set-Content -Encoding utf8 (Join-Path $app 'LEEME.txt')

Compress-Archive -Path $app -DestinationPath (Join-Path $dist 'BajoStudio-portable.zip')
Get-ChildItem $dist -Recurse | Select-Object FullName, Length
