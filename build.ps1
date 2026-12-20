param(
    [string]$Compiler = "$env:USERPROFILE\.platformio\packages\toolchain-xtensa-esp-elf\bin\xtensa-esp32s3-elf-gcc.exe",
    [string]$HostRoot = '',
    [string]$Scratch = "$env:TEMP\minecraft-s3",
    [string]$OutputDir = "$PSScriptRoot\package\modules"
)
$ErrorActionPreference = 'Stop'
$cc = (Resolve-Path -LiteralPath $Compiler).Path
$prefix = $cc -replace 'gcc(\.exe)?$',''
$abi = if ($HostRoot) { Join-Path $HostRoot 'src/dynmod' } else { Join-Path $PSScriptRoot 'firmware/include' }
$abi = (Resolve-Path -LiteralPath $abi).Path
$inc = Join-Path $PSScriptRoot 'engine/include'
$lib = Join-Path $PSScriptRoot 'engine/lib/libsoftgpu.a'
$source = Join-Path $PSScriptRoot 'src'
if ((Get-FileHash -LiteralPath $lib -Algorithm SHA256).Hash -ne '7CA05F3D6E98CB0572F21CC1F62690AC953454489F391920DAD8AAABE5C515A8') {
    throw 'Wrong Minecraft SoftGPU archive. Restore engine/lib or update the archive and its matching headers together.'
}
$work = (New-Item -ItemType Directory -Force -Path $Scratch).FullName
$dest = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
$flags = @(
    '-std=gnu11','-DS3R_RENDER_ONLY','-O3','-ffast-math','-ffp-contract=fast',
    '-fno-strict-aliasing','-Wall','-Wextra','-Werror=implicit-function-declaration',
    '-ffunction-sections','-fdata-sections','-fvisibility=hidden','-mlongcalls','-fPIC',
    '-fno-builtin','-fno-jump-tables','-fno-tree-switch-conversion',
    '-fno-tree-loop-distribute-patterns',"-I$inc","-I$source","-I$abi"
)
$units = 'world','play','fauna','creatures','scene','tiles','hud','paging','frontier','combat','drops','tour','module'
$files = @($units | ForEach-Object { Join-Path $source "$_.c" })
$elf = Join-Path $work 'minecraft.elf'
$so = Join-Path $dest 'minecraft.so'
$old = $env:TEMP,$env:TMP,$env:TMPDIR
try {
    $env:TEMP = $env:TMP = $env:TMPDIR = $work
    & $cc @flags @files $lib -shared -nostdlib -nostartfiles '-Wl,--no-relax,-z,nocombreloc,--gc-sections,--strip-discarded,--no-undefined' -lgcc -o $elf
    if ($LASTEXITCODE) { throw 'Minecraft link failed' }
    $symbols = & ($prefix+'readelf.exe') -W --dyn-syms $elf
    if ($LASTEXITCODE -or ($symbols -match 'UND\s+\S+')) { throw 'Module has unresolved symbols' }
    foreach ($entry in 'module_query_v1','module_create_v2','module_luaopen_v1','module_destroy_v1') {
        if (!($symbols -match "GLOBAL.* $entry$")) { throw "Missing module export $entry" }
    }
    & ($prefix+'strip.exe') --strip-unneeded --remove-section=.comment --remove-section=.got.loc --remove-section=.dynamic --remove-section=.xt.lit --remove-section=.xt.prop --remove-section=.xtensa.info -o $so $elf
    if ($LASTEXITCODE) { throw 'Strip failed' }
    Get-FileHash -LiteralPath $so -Algorithm SHA256
} finally {
    $env:TEMP,$env:TMP,$env:TMPDIR = $old
}
