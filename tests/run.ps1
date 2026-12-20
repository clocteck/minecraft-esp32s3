param(
    [Parameter(Mandatory)][string]$EngineRoot,
    [string]$Compiler = 'gcc',
    [string]$Scratch = "$env:TEMP\minecraft-preview"
)
# Optional host regression suite. The ESP32-S3 archive cannot be linked on a PC.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = (Resolve-Path -LiteralPath $EngineRoot).Path
$cc = (Get-Command $Compiler -CommandType Application -ErrorAction Stop).Source
$dir = (New-Item -ItemType Directory -Force -Path $Scratch).FullName
$header = Get-Content -LiteralPath "$engine/include/raster.h" -Raw
if ($header -notmatch 'MAX_VERTS\s+32768\b' -or $header -notmatch 'MAX_TRIS\s+20480\b') {
    throw 'Expected the Minecraft desktop profile of SoftGPU 1.3.2 (32768 vertices, 20480 triangles).'
}
$units = 'world','play','fauna','creatures','scene','tiles','hud','paging','frontier','combat','drops','tour'
$sources = @($units | ForEach-Object { Join-Path $root "src/$_.c" })
$sources += @('runtime','geometry','mesh','light','model','raster' | ForEach-Object { Join-Path $engine "src/$_.c" })
$old = $env:TEMP,$env:TMP,$env:TMPDIR,$env:PATH
Push-Location -LiteralPath $dir
try {
    $env:TEMP = $env:TMP = $env:TMPDIR = $dir
    $env:PATH = (Split-Path $cc -Parent) + [IO.Path]::PathSeparator + $env:PATH
    # Match the public entry point provided by the Xtensa archive.
    @'
#include "internal.h"
Bounds s3r_chunk_bounds(float x0,float x1,float y0,float y1,float nearZ,float farZ) {
    return s3r_project_bounds(x0,x1,y0,y1,nearZ,farZ);
}
'@ | Set-Content -LiteralPath bounds.c -Encoding utf8NoBOM
    & $cc -std=gnu99 -O2 -ffast-math -fno-strict-aliasing -DS3R_RENDER_ONLY -DMINECRAFT_HOST "-I$root/src" "-I$root/engine/include" "-I$engine/src" @sources bounds.c "$PSScriptRoot/preview.c" -o preview.exe
    if ($LASTEXITCODE) { throw 'Desktop compile failed' }
    & "$dir/preview.exe"
    if ($LASTEXITCODE) { throw 'Gameplay regression' }
    & "$dir/preview.exe" tour
    if ($LASTEXITCODE) { throw 'Tour regression' }
} finally {
    Pop-Location
    $env:TEMP,$env:TMP,$env:TMPDIR,$env:PATH = $old
}
