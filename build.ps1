# Native Windows PowerShell build script for Clone 3D (PS Vita / VitaSDK)
$ErrorActionPreference = "Stop"

$VitaSdk = if ($env:VITASDK) { $env:VITASDK } else { "C:\vitasdk" }
$BinDir = Join-Path $VitaSdk "bin"
$env:PATH = "$BinDir;" + $env:PATH

$Gxx = Join-Path $BinDir "arm-vita-eabi-g++.exe"
$VitaElfCreate = Join-Path $BinDir "vita-elf-create.exe"
$VitaMakeFself = Join-Path $BinDir "vita-make-fself.exe"
$VitaMksfoex = Join-Path $BinDir "vita-mksfoex.exe"
$VitaPackVpk = Join-Path $BinDir "vita-pack-vpk.exe"

if (-not (Test-Path $Gxx)) {
    throw "VitaSDK compiler not found at $Gxx"
}

$BuildDir = "build"
$ObjDir = Join-Path $BuildDir "obj"
if (-not (Test-Path $ObjDir)) {
    New-Item -ItemType Directory -Path $ObjDir -Force | Out-Null
}

$Sources = @(
    "src/engine.cpp",
    "src/gfx.cpp",
    "src/assets.cpp",
    "src/resource_manager.cpp",
    "src/audio.cpp",
    "src/midi_synth.cpp",
    "src/bitmap_font.cpp",
    "src/world_state.cpp",
    "src/portal_clipper.cpp",
    "src/collision_physics.cpp",
    "src/unit_animation.cpp",
    "src/rasterizer.cpp",
    "src/unit_ai.cpp",
    "src/level_loader.cpp",
    "src/scene_renderer.cpp",
    "src/combat_world.cpp",
    "src/level_mechanics.cpp",
    "src/cutscene_engine.cpp",
    "src/invaders_minigame.cpp",
    "src/menu_ui.cpp",
    "src/loc.cpp",
    "third_party/stb/stb_image_impl.cpp",
    "src_vita/main.cpp",
    "src_vita/platform_vita.cpp",
    "src_vita/display_vita.cpp",
    "src_vita/input_vita.cpp",
    "src_vita/jar_unpack.cpp",
    "src_vita/net_vita.cpp"
)

$GenDir = "src/gen"
if (Test-Path $GenDir) {
    Get-ChildItem -Path $GenDir -Filter "*.cpp" | ForEach-Object {
        $Sources += $_.FullName
    }
}

$CxxFlags = @(
    "-std=c++17",
    "-O2",
    "-Wall",
    "-Wextra",
    "-fwrapv",
    "-fno-strict-aliasing",
    "-Wno-unused-variable",
    "-Wno-unused-but-set-variable",
    "-Isrc",
    "-Isrc_vita",
    "-Ithird_party/stb"
)

$LdFlags = @(
    "-Wl,-q",
    "-Wl,-z,nocopyreloc"
)

$Libs = @(
    "-lSceDisplay_stub",
    "-lSceGxm_stub",
    "-lSceCtrl_stub",
    "-lSceTouch_stub",
    "-lSceAppMgr_stub",
    "-lSceAppUtil_stub",
    "-lSceAudio_stub",
    "-lSceNet_stub",
    "-lSceNetCtl_stub",
    "-lSceCommonDialog_stub",
    "-lSceIofilemgr_stub",
    "-lSceSysmodule_stub",
    "-lSceSysmem_stub",
    "-lScePower_stub",
    "-lSceProcessmgr_stub",
    "-lSceKernelThreadMgr_stub",
    "-lm"
)

$Objects = @()
foreach ($src in $Sources) {
    $safeName = ($src -replace "[/\\:]", "_") + ".o"
    $obj = Join-Path $ObjDir $safeName
    $Objects += $obj
    Write-Host "Compiling $src..."
    & $Gxx @CxxFlags -c $src -o $obj
    if ($LASTEXITCODE -ne 0) {
        throw "Compilation failed for $src"
    }
}

$ElfPath = Join-Path $BuildDir "clone3d.elf"
$VelfPath = Join-Path $BuildDir "clone3d.velf"
$SelfPath = Join-Path $BuildDir "eboot.bin"
$SfoPath = Join-Path $BuildDir "param.sfo"
$VpkPath = Join-Path $BuildDir "clone3d.vpk"

Write-Host "Linking $ElfPath..."
& $Gxx @LdFlags @Objects @Libs -o $ElfPath
if ($LASTEXITCODE -ne 0) {
    throw "Linking failed"
}

Write-Host "Creating VELF..."
& $VitaElfCreate $ElfPath $VelfPath
if ($LASTEXITCODE -ne 0) {
    throw "vita-elf-create failed"
}

Write-Host "Creating SELF (eboot.bin)..."
& $VitaMakeFself -s $VelfPath $SelfPath
if ($LASTEXITCODE -ne 0) {
    throw "vita-make-fself failed"
}

Write-Host "Generating param.sfo..."
& $VitaMksfoex -s "APP_VER=01.00" -s "TITLE_ID=CLONE3D01" "Clone 3D" $SfoPath
if ($LASTEXITCODE -ne 0) {
    throw "vita-mksfoex failed"
}

$PackArgs = @(
    "-a", "src_vita/sce_sys/icon0.png=sce_sys/icon0.png",
    "-a", "src_vita/sce_sys/pic0.png=sce_sys/pic0.png",
    "-a", "src_vita/sce_sys/livearea/contents/bg.png=sce_sys/livearea/contents/bg.png",
    "-a", "src_vita/sce_sys/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png",
    "-a", "src_vita/sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml",
    "-a", "src_vita/or_wide.png=data/or_wide.png",
    "-s", $SfoPath, "-b", $SelfPath, $VpkPath
)

Write-Host "Packing $VpkPath..."
& $VitaPackVpk @PackArgs
if ($LASTEXITCODE -ne 0) {
    throw "vita-pack-vpk failed"
}

$vpkInfo = Get-Item $VpkPath
Write-Host "SUCCESS: Built $($vpkInfo.FullName) ($($vpkInfo.Length) bytes)"
