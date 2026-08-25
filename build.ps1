$files = Get-ChildItem -Path "firmware\APP", "firmware\Board", "firmware\BSP", "firmware\Libraries\src", "firmware\Project" -Filter "*.c" -Recurse | Where-Object {
    $_.Name -ne "cw32f030_systick.c"
}

$objects = @()

foreach ($file in $files) {
    # 避免多个目录中同名文件覆盖导致编译异常，或者出现同名 .o 在 objects 里重复两次
    # 这里用 FullName 做哈希，或者更简单的，我们直接排除不需要的文件即可
    $obj = "firmware\Project\" + $file.BaseName + ".o"
    if ($objects -notcontains $obj) {
        $objects += $obj
    }
    
    Write-Host "Compiling $($file.Name)..."
    & arm-none-eabi-gcc -c -mcpu=cortex-m0plus -mthumb -Os -D__CW32F030C8T6__ -DUSE_STDPERIPH_DRIVER -ffunction-sections -fdata-sections -I"firmware\APP" -I"firmware\Board" -I"firmware\BSP" -I"firmware\Libraries\inc" -I"firmware\Libraries\inc\CMSIS" $file.FullName -o $obj
    if ($LASTEXITCODE -ne 0) {
        Write-Host "ERROR: Compilation failed for $($file.Name)" -ForegroundColor Red
        exit 1
    }
}

Write-Host "Linking..."
$link_args = @("-mcpu=cortex-m0plus", "-mthumb", "-Os", "-ffunction-sections", "-fdata-sections", "-T", "firmware\Project\cw32f030.ld", "-Wl,--gc-sections", "-Wl,-Map=firmware\Project\Project.map", "--specs=nano.specs", "--specs=nosys.specs", "-u", "_printf_float") + $objects + @("-o", "firmware\Project\Project.elf")
& arm-none-eabi-gcc @link_args
if ($LASTEXITCODE -ne 0) {
    Write-Host "ERROR: Linking failed" -ForegroundColor Red
    exit 1
}

# 确保输出目录存在
New-Item -ItemType Directory -Force -Path "firmware\Project\MDK\Objects" | Out-Null

Write-Host "Generating HEX..."
arm-none-eabi-objcopy -O ihex "firmware\Project\Project.elf" "firmware\Project\MDK\Objects\Project.hex"
if ($LASTEXITCODE -ne 0) {
    Write-Host "ERROR: HEX generation failed" -ForegroundColor Red
    exit 1
}

# 输出固件大小信息
Write-Host ""
Write-Host "=== Build Successful ===" -ForegroundColor Green
arm-none-eabi-size "firmware\Project\Project.elf"
Write-Host ""
Write-Host "HEX file: firmware\Project\MDK\Objects\Project.hex"
