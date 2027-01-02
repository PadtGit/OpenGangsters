<#
.SYNOPSIS
  Installs the C++ build tools (if missing), builds the OpenGangsters 2x-art branch in its own folder,
  and creates two launchers: one with the 2x art pack, one without (for before/after screenshots).

.NOTES
  Run in an ELEVATED PowerShell (Run as administrator), because the Visual Studio Build Tools installer needs it:
    powershell -ExecutionPolicy Bypass -File .\setup-and-build.ps1
  Safe to re-run: each stage is skipped if already done.
  Never writes to the original game folder or to an installed OpenGangsters. Everything goes under $WorkRoot.
  Download size is roughly 6-8 GB for the build tools; the first CMake configure also downloads SDL3.
#>
[CmdletBinding()]
param(
    [string]$GameRoot = 'D:\Game_AI\Gangsters',                          # original game (read only)
    [string]$PackRoot = 'D:\Game_AI\Gangsters\_upscale_pilot\full',       # upscaled 2x art
    [string]$MixRoot  = 'D:\Game_AI\Gangsters\_upscale_pilot\full_mix',   # optional 2nd pack (A buttons/icons + B terrain)
    [string]$WorkRoot = 'D:\Game_AI\Gangsters\_og_build',                 # source, build output, launchers
    [string]$Repo     = 'https://github.com/PadtGit/OpenGangsters.git',
    [string]$Branch   = 'claude/project-thread-a2l3n4'
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'      # Windows PowerShell 5.1: progress bars make downloads very slow
try { [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12 } catch {}
function Step($m) { Write-Host "`n=== $m" -ForegroundColor Cyan }
# Run a native program. Windows PowerShell 5.1 turns any stderr output (git and cmake write progress there)
# into a terminating error under 'Stop', so relax that for the call and check the exit code instead.
function Invoke-Native([string]$Exe, [string[]]$ArgList) {
    $old = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { & $Exe @ArgList 2>&1 | ForEach-Object { "$_" | Write-Host } }
    finally { $ErrorActionPreference = $old }
    if ($LASTEXITCODE -ne 0) { throw "$Exe exited with code $LASTEXITCODE" }
}

# ---- 0. sanity -------------------------------------------------------------
Step 'Checking folders'
if (-not (Test-Path (Join-Path $GameRoot 'Graphics'))) { throw "No Graphics folder in $GameRoot - wrong -GameRoot?" }
if (-not (Test-Path $PackRoot)) { Write-Warning "Pack folder $PackRoot not found; the 2x launcher will have nothing to load." }
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { throw 'git is not on PATH (it is at C:\Program Files\Git\cmd; add it to PATH).' }
New-Item -ItemType Directory -Force $WorkRoot | Out-Null

# ---- 1. Visual Studio Build Tools (C++ workload; includes CMake and the Windows SDK) -----
function Find-VS {
    $vw = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vw)) { return $null }
    $p = & $vw -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($p) { return $p } else { return $null }
}
Step 'Visual Studio C++ build tools'
$vs = Find-VS
if (-not $vs) {
    $isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $isAdmin) { throw 'Not elevated. Re-run this script from an administrator PowerShell to install the build tools.' }
    $boot = Join-Path $env:TEMP 'vs_BuildTools.exe'
    Write-Host 'Downloading the Visual Studio Build Tools installer from Microsoft...'
    Invoke-WebRequest 'https://aka.ms/vs/17/release/vs_BuildTools.exe' -OutFile $boot
    Write-Host 'Installing Desktop development with C++ + recommended parts (CMake, Windows SDK). This takes a while.'
    $vsArgs = @('--passive','--wait','--norestart','--nocache',
                '--add','Microsoft.VisualStudio.Workload.VCTools','--includeRecommended')
    $p = Start-Process $boot -ArgumentList $vsArgs -Wait -PassThru
    if ($p.ExitCode -notin 0,3010) { throw "Build Tools installer exited with code $($p.ExitCode)" }
    $vs = Find-VS
    if (-not $vs) { throw 'Build Tools installed but vswhere cannot find them; reboot and re-run.' }
}
Write-Host "Using Visual Studio at $vs"

# CMake: prefer one on PATH, else the copy bundled with Visual Studio
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $cmake = Get-ChildItem $vs -Recurse -Filter cmake.exe -ErrorAction SilentlyContinue |
             Where-Object { $_.FullName -match 'CMake\\bin' } | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $cmake) { throw 'cmake.exe not found. In Visual Studio Installer add "C++ CMake tools for Windows".' }
Write-Host "Using CMake at $cmake"

# ---- 2. source -------------------------------------------------------------
Step "Getting the source ($Branch)"
$src = Join-Path $WorkRoot 'src'
if (-not (Test-Path (Join-Path $src '.git'))) {
    Invoke-Native 'git' @('clone','--branch',$Branch,'--single-branch',$Repo,$src)
} else {
    # the first clone was --single-branch: let origin track this branch too, or checkout cannot find it
    Invoke-Native 'git' @('-C',$src,'remote','set-branches','--add','origin',$Branch)
    Invoke-Native 'git' @('-C',$src,'fetch','origin',$Branch)
    Invoke-Native 'git' @('-C',$src,'checkout',$Branch)
    Invoke-Native 'git' @('-C',$src,'merge','--ff-only',"origin/$Branch")
}
Invoke-Native 'git' @('-C',$src,'log','--oneline','-1')

# ---- 3. build --------------------------------------------------------------
Step 'Configuring (downloads SDL3 the first time)'
$out = Join-Path $WorkRoot 'out'
Invoke-Native $cmake @('-S',$src,'-B',$out,'-G','Visual Studio 17 2022','-A','x64','-DGOC_MULTIPLAYER=OFF','-DGOC_BUILD_TESTS=OFF')
Step 'Building OpenGangsters (RelWithDebInfo)'
Invoke-Native $cmake @('--build',$out,'--config','RelWithDebInfo','--target','OpenGangsters','--parallel')

# ---- 4. run folder + launchers --------------------------------------------
Step 'Creating the run folder and launchers'
$run = Join-Path $WorkRoot 'run'          # saves and settings.ini land here, not in your game folder
New-Item -ItemType Directory -Force $run | Out-Null
Copy-Item (Join-Path $out 'bin\RelWithDebInfo\*') $run -Recurse -Force
$exe = Join-Path $run 'OpenGangsters.exe'
if (-not (Test-Path $exe)) { throw "Build finished but $exe is missing" }

@"
@echo off
rem 2x art ON. [hires] lines in the console show how many tiles/frames were linked.
cd /d "$run"
set OG_HIRES_DIR=$PackRoot
"$exe" --game-root "$GameRoot"
pause
"@ | Set-Content (Join-Path $WorkRoot 'run-2x.cmd') -Encoding ASCII

@"
@echo off
rem Same build, 2x art OFF (original look) for before/after comparison.
cd /d "$run"
set OG_HIRES_DIR=
"$exe" --game-root "$GameRoot"
pause
"@ | Set-Content (Join-Path $WorkRoot 'run-original.cmd') -Encoding ASCII

# Optional second pack: the launcher is written even if the folder does not exist yet.
@"
@echo off
rem 2x art ON, mix pack (A for buttons/icons, B for terrain/buildings).
if not exist "$MixRoot" (
  echo The mix pack folder $MixRoot does not exist yet.
  pause
  exit /b 1
)
cd /d "$run"
set OG_HIRES_DIR=$MixRoot
"$exe" --game-root "$GameRoot"
pause
"@ | Set-Content (Join-Path $WorkRoot 'run-2x-mix.cmd') -Encoding ASCII

Step 'Done'
Write-Host "Launch 2x mix pack : $WorkRoot\run-2x-mix.cmd (needs $MixRoot)"
Write-Host "Launch with 2x art : $WorkRoot\run-2x.cmd"
Write-Host "Launch original art: $WorkRoot\run-original.cmd"
Write-Host 'Your installed OpenGangsters and the original game files were not touched.'
