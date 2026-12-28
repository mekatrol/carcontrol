param(
    [string]$Workspace,
    [ValidateSet('set-target','clean','fullclean','build','flash','monitor')]
    [string]$Action,
    [string]$Value
)

$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $Workspace
$target = if ($Action -eq 'set-target') {
    $Value
} elseif (Test-Path .car-target) {
    (Get-Content .car-target -Raw).Trim()
} else {
    throw 'Run Select target first.'
}
if ($target -notin 'esp32s3','esp32c6') { throw 'Expected esp32s3 or esp32c6' }
$build = "build-$target"

if ($Action -eq 'set-target') {
    $clang = (Get-Content .clangd -Raw) -replace 'CompilationDatabase: build-\S+', "CompilationDatabase: $build"
    Set-Content .clangd $clang -NoNewline
    $config = @{
        configurations = @(@{
            name = 'ESP-IDF'
            compileCommands = "${workspaceFolder}/$build/compile_commands.json"
        })
    }
    $config | ConvertTo-Json -Depth 4 | Set-Content .vscode/c_cpp_properties.json
    Set-Content .car-target $target
    Write-Host "Selected $target"
    exit 0
}

if ($Action -eq 'clean') {
    if (!(Test-Path $build -PathType Container)) { exit 0 }
    $Action = 'fullclean'
}

if (!$env:IDF_PYTHON_ENV_PATH) {
    $idf = $env:IDF_PATH
    if (!$idf) {
        $idf = (Get-Content .vscode/settings.json -Raw | ConvertFrom-Json).'idf.currentSetup'
    }
    $tools = $env:IDF_TOOLS_PATH
    if (!$tools) { $tools = "$HOME/.espressif" }
    $version = Split-Path (Split-Path $idf) -Leaf
    if ($version -match '^v(\d+\.\d+)') {
        $python = Get-Item "$tools/python_env/idf$($Matches[1])_py*_env/Scripts/python.exe" |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($python) { $env:Path = "$($python.DirectoryName);$env:Path" }
    }
    . "$idf/export.ps1"
}

$options = @('-B', $build, '-D', "IDF_TARGET=$target", '-D', "SDKCONFIG=$Workspace/sdkconfig.$target")
if ($Action -in 'flash','monitor') {
    if ($Value -and $Value -ne 'auto') { $options += @('-p', $Value) }
}
& python "$env:IDF_PATH/tools/idf.py" @options $Action
exit $LASTEXITCODE
