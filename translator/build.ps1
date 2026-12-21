<#
MCM Auto Translator - reproducible build of mcmat_translator.dll and mcmat_cli.exe.

  powershell -ExecutionPolicy Bypass -File build.ps1            # fetch sources if missing, patch, configure, build
  powershell -ExecutionPolicy Bypass -File build.ps1 -Clean     # same, after deleting the build directory
  powershell -ExecutionPolicy Bypass -File build.ps1 -Preset release-avx2

Needs: Visual Studio 2022 (Build Tools are enough) with the C++ workload, which also brings CMake
and Ninja; git; internet access on the first run (sources + PCRE2 tarball).

What it does:
  1. clones https://github.com/mozilla/translations at the pinned commit into extern\translations
     (sparse: only inference\) and checks out the three submodules that are needed
     (ssplit-cpp, sentencepiece, intgemm);
  2. applies patches\0001-marian-fork.patch, 0002-sentencepiece.patch and 0003-intgemm-os-avx.patch (skipped when
     already applied);
  3. configures and builds with CMake + Ninja + MSVC (see CMakeLists.txt and CMakePresets.json).

Output: build\<preset>\bin\mcmat_translator.dll and mcmat_cli.exe.
#>
param(
  [string]$Preset = "release",
  [switch]$Clean
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$commit = "69c16b73f5e907466799d79e14b8df2241479c41"   # mozilla/translations, main, 2026-12
$repo = Join-Path $root "extern\translations"
$submodules = @(
  "inference/3rd_party/ssplit-cpp",
  "inference/marian-fork/src/3rd_party/sentencepiece",
  "inference/marian-fork/src/3rd_party/intgemm"
)

function Invoke-Checked {
  param([string]$What, [scriptblock]$Command)
  & $Command
  if ($LASTEXITCODE -ne 0) { throw "$What failed (exit code $LASTEXITCODE)" }
}

# ---- 1. sources ------------------------------------------------------------------------------
if (-not (Test-Path (Join-Path $repo ".git"))) {
  New-Item -ItemType Directory -Force (Join-Path $root "extern") | Out-Null
  Invoke-Checked "git clone" { git clone --filter=blob:none --no-checkout https://github.com/mozilla/translations.git $repo }
  Invoke-Checked "git sparse-checkout" { git -C $repo sparse-checkout set --cone inference }
  Invoke-Checked "git checkout" { git -C $repo checkout --quiet $commit }
}
$head = (git -C $repo rev-parse HEAD).Trim()
if ($head -ne $commit) { throw "extern\translations is at $head, expected $commit" }
foreach ($m in $submodules) {
  Invoke-Checked "git submodule update $m" { git -C $repo submodule update --init --depth 1 $m }
}

# ---- 2. patches ------------------------------------------------------------------------------
function Apply-Patch {
  param([string]$Dir, [string]$Patch)
  # "Would the reverse patch apply?" = already applied. Run through cmd so that git's stderr
  # (expected when the patch is not applied yet) does not stop this script.
  cmd /c "git -C `"$Dir`" apply --ignore-whitespace --reverse --check `"$Patch`" >nul 2>nul"
  if ($LASTEXITCODE -eq 0) { Write-Host "already applied: $(Split-Path -Leaf $Patch)"; return }
  Invoke-Checked "git apply $(Split-Path -Leaf $Patch)" { git -C $Dir apply --ignore-whitespace $Patch }
  Write-Host "applied: $(Split-Path -Leaf $Patch)"
}
Apply-Patch $repo (Join-Path $root "patches\0001-marian-fork.patch")
Apply-Patch (Join-Path $repo "inference\marian-fork\src\3rd_party\sentencepiece") (Join-Path $root "patches\0002-sentencepiece.patch")
Apply-Patch (Join-Path $repo "inference\marian-fork\src\3rd_party\intgemm") (Join-Path $root "patches\0003-intgemm-os-avx.patch")

# ---- 3. configure + build --------------------------------------------------------------------
if ($Clean) {
  $buildDir = Join-Path $root "build\$Preset"
  if (Test-Path $buildDir) { Remove-Item -Recurse -Force $buildDir }
}
$envCmd = Join-Path $root "env.cmd"
Push-Location $root
try {
  Invoke-Checked "cmake configure" { cmd /c "`"$envCmd`" cmake --preset $Preset" }
  Invoke-Checked "cmake build" { cmd /c "`"$envCmd`" cmake --build --preset $Preset" }
  Invoke-Checked "dumpbin" { cmd /c "`"$envCmd`" dumpbin /dependents build\$Preset\bin\mcmat_translator.dll" }
} finally {
  Pop-Location
}
Get-Item (Join-Path $root "build\$Preset\bin\mcmat_translator.dll"), (Join-Path $root "build\$Preset\bin\mcmat_cli.exe") |
  Format-Table Name, Length, LastWriteTime
