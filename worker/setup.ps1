# Optional Windows x64 HTDemucs 6s runtime, for local evaluation only.
# Invoke explicitly after reviewing the checkpoint terms. Never run by build.ps1.
param([switch]$VerifyOnly)
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$deps = Join-Path $project 'build/deps'
$dist = Join-Path $project 'dist'
$runtime = Join-Path $dist 'runtime'
$packages = Join-Path $runtime 'packages'
$bootstrap = Join-Path $deps 'bootstrap'
$python = Join-Path $runtime 'python.exe'
$weight = '5c90dfd2-34c22ccb.th'
$modelHash = '34c22ccb381c6f9fdbf324f04e1e2fe21aaaf293f5ded163a162697ff9a02ddd'

function Get-VerifiedPackage($file, $url, $hash) {
    if (!(Test-Path -LiteralPath $file)) {
        curl.exe -fLsS --retry 2 $url -o $file
        if ($LASTEXITCODE) { throw "Download failed for $url" }
    }
    if ((Get-FileHash -LiteralPath $file).Hash -ne $hash) { throw "Checksum mismatch for $file" }
}
function Expand-WorkerPackage($file, $destination) {
    tar.exe -xf $file -C $destination
    if ($LASTEXITCODE) { throw "Cannot extract $file" }
}
function Install-WorkerFiles {
    New-Item -ItemType Directory -Force -Path $packages,$bootstrap,"$dist/models" | Out-Null
    Get-VerifiedPackage "$deps/py311.zip" 'https://www.python.org/ftp/python/3.11.9/python-3.11.9-embed-amd64.zip' '009d6bf7e3b2ddca3d784fa09f90fe54336d5b60f0e0f305c37f400bf83cfd3b'
    Expand-WorkerPackage "$deps/py311.zip" $runtime
    Set-Content -LiteralPath "$runtime/python311._pth" -Value @('python311.zip','.','packages') -Encoding ascii

    $archives = @(
        @('pip/25.2','pip-25.2-py3-none-any.whl','6d67a2b4e7f14d8b31b8b52648866fa717f45a1eb70e83002f4331d07e953717',''),
        @('demucs/4.0.1','demucs-4.0.1.tar.gz','e45a5a788bae79767c37bbf6e69aae03862ddcca05550fb79b926346a177d713','demucs'),
        @('dora-search/0.1.12','dora_search-0.1.12.tar.gz','2956fd2c4c7e4b9a4830e83f0d4cf961be45cfba1a2f0570281e91d15ac516fb','dora'),
        @('julius/0.2.7','julius-0.2.7.tar.gz','3c0f5f5306d7d6016fcc95196b274cae6f07e2c9596eed314e4e7641554fbb08','julius'),
        @('treetable/0.2.6','treetable-0.2.6.tar.gz','7e1d62dbce503fbf24561aee1461b8fbcc2c232ff45661c3b9d0c2081c795bdf','treetable'),
        @('antlr4-python3-runtime/4.9.3','antlr4-python3-runtime-4.9.3.tar.gz','f224469b4168294902bb1efa80a8bf7855f24c99aef99cbefc1bcd3cce77881b','src/antlr4')
    )
    foreach ($entry in $archives) {
        $id,$name,$sha,$module = $entry
        $archive = "$bootstrap/$name"
        $url = ''
        if (!(Test-Path -LiteralPath $archive)) {
            $meta = Invoke-RestMethod "https://pypi.org/pypi/$id/json"
            $url = ($meta.urls | Where-Object filename -eq $name).url
        }
        Get-VerifiedPackage $archive $url $sha
        if ($module) {
            Expand-WorkerPackage $archive $bootstrap
            $folder = $name.Replace('.tar.gz','')
            Copy-Item -LiteralPath "$bootstrap/$folder/$module" -Destination $packages -Recurse -Force
            if (Test-Path "$bootstrap/$folder/LICENSE") {
                Copy-Item -LiteralPath "$bootstrap/$folder/LICENSE" -Destination "$packages/$module-LICENSE.txt"
            }
        }
    }

    $pip = "$bootstrap/pip-25.2-py3-none-any.whl"
    & $python -I -B -c "import sys,runpy;sys.path.insert(0,sys.argv.pop(1));runpy.run_module('pip',run_name='__main__')" $pip --disable-pip-version-check install --target $packages --no-compile --no-cache-dir --no-deps --only-binary=:all: -r "$PSScriptRoot/packages.txt"
    if ($LASTEXITCODE) { throw 'Cannot install private dependencies.' }
    $wheels = @{
        torch='cfb2c640a8955fbd8686c056802f53a512b610c098960d6dad5800cbc16c02b6'
        torchaudio='48e19338f6fd24588cd5608b21087d00b80e30ddf054d9ce83f792a4b0025d7f'
    }
    foreach ($name in $wheels.Keys) {
        $wheel = "$name-2.8.0+cu126-cp311-cp311-win_amd64.whl"
        Get-VerifiedPackage "$deps/$wheel" ("https://download.pytorch.org/whl/cu126/"+$wheel.Replace('+','%2B')) $wheels[$name]
        Expand-WorkerPackage "$deps/$wheel" $packages
    }
    Get-VerifiedPackage "$deps/$weight" "https://dl.fbaipublicfiles.com/demucs/hybrid_transformer/$weight" $modelHash
    Copy-Item -LiteralPath "$deps/$weight" -Destination "$dist/models"
    Copy-Item -LiteralPath "$PSScriptRoot/separate.py" -Destination $dist
}

$oldTemp,$oldTmp,$oldConfig=$env:TEMP,$env:TMP,$env:PIP_CONFIG_FILE
try {
    if (!$VerifyOnly) {
        New-Item -ItemType Directory -Force -Path $bootstrap | Out-Null
        $env:TEMP=$bootstrap
        $env:TMP=$bootstrap
        $env:PIP_CONFIG_FILE='NUL'
        Install-WorkerFiles
    }
    if ((Get-FileHash "$dist/models/$weight").Hash -ne $modelHash) { throw 'Unexpected model checksum.' }
    if ((Get-FileHash "$dist/separate.py").Hash -ne (Get-FileHash "$PSScriptRoot/separate.py").Hash) { throw 'Worker needs updating.' }
    & $python -I -B -X utf8 -c "import torch, torchaudio, demucs.htdemucs; print(torch.__version__, torch.cuda.get_device_name() if torch.cuda.is_available() else 'CPU')"
    if ($LASTEXITCODE) { throw 'Private runtime verification failed.' }
} finally {
    $env:TEMP,$env:TMP,$env:PIP_CONFIG_FILE=$oldTemp,$oldTmp,$oldConfig
}
