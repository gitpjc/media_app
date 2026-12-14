param([string]$Python = "python")
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$tools = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
$deps = "$PWD\build\deps"
New-Item -ItemType Directory -Force $deps | Out-Null
function Invoke-Checked {
    param($Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE) { throw "$Program failed with exit code $LASTEXITCODE" }
}
function Get-Dependency($Folder, $Archive, $Url, $Hash) {
    if (Test-Path "$deps\$Folder") { return }
    $path = "$deps\$Archive"
    Invoke-Checked curl.exe @('-fLsS', $Url, '-o', $path)
    if ((Get-FileHash $path).Hash -ne $Hash) { throw "Unexpected checksum for $Archive" }
    Invoke-Checked tar.exe @('-xf', $path, '-C', $deps)
}
Get-Dependency 'ffmpeg-9.1-full_build-shared' 'ffmpeg.7z' 'https://www.gyan.dev/ffmpeg/builds/packages/ffmpeg-9.1-full_build-shared.7z' '6BC6F09CD4379ED914489728044C1E0115861A9D47F7A1C07D71B8BEC02708D7'
Get-Dependency 'soundtouch' 'st.tar.gz' 'https://www.surina.net/soundtouch/soundtouch-2.3.3.tar.gz' '43B23DFAC2F64A3AFF55D64BE096FFC7B73842C3F5665CAFF44975633A975A99'
if (!(Test-Path "$deps\6.8.3\msvc2022_64\bin\Qt6Widgets.dll")) {
    Push-Location $deps
    try {
        Invoke-Checked $Python @('-m','pip','install','--no-cache-dir','--target','aqt','aqtinstall==3.3.0')
        $env:PYTHONPATH = "$deps\aqt"
        Invoke-Checked $Python @('-m','aqt','install-qt','windows','desktop','6.8.3','win64_msvc2022_64','--archives','qtbase','--outputdir','.')
    } finally { Pop-Location }
}
Invoke-Checked "$tools\cmake.exe" @('-S','.','-B','build/native','-A','x64')
Invoke-Checked "$tools\cmake.exe" @('--build','build/native','--config','Release','--parallel','4')
Invoke-Checked "$tools\ctest.exe" @('--test-dir','build/native','-C','Release','--output-on-failure')
