# Optional, local evaluation only. Use the existing verified project assets.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$target = Join-Path $root 'dist/models'
$files = @{
    'd12395a8-e57c48e6.th' = 'e57c48e6b0e38af4f7118d7bd08c49f0a0c0edf7d09143bdd902ea0d237303e6'
    'scformer/model.ckpt' = '34e1d65708d77491012aeeda3c0a84a6e8da67bc967c75bc2fabcb7ed541f3cb'
    'scformer/model.yaml' = 'b266174fc1333a3335f9808293d896df8878e7a73c0435b8bd1ea85e8f77de17'
    'scformer/scnet_roformer.py' = 'b974b5e496bf6cd2cfeecce92f394a1d96a1c335be09e365506b29e843090023'
    'mel.ckpt' = '87201f4d31afb5bc79993230fc49446918425574db48c01c405e44f365c7559e'
    'mel.py' = '67a939567beca905661f6c386f0960a45434e41b6c792d8d44b6f47f4b1391ce'
    'attend.py' = '9e2bc619b93482c61bf18b807f170c5a95f94a68dc7832171b3377d8114ad661'
    'rotary_embedding_torch.py' = '755926542e3478d0f27d99b75db7e374b29df83b489e1251b8abee2bca3c79c7'
}
New-Item -ItemType Directory -Force -Path $target | Out-Null
foreach ($name in $files.Keys) {
    $src = Join-Path "$root/scratch/phase3" $name
    if ((Get-FileHash -LiteralPath $src).Hash -ne $files[$name]) { throw "Unexpected checksum for $src" }
    Copy-Item -LiteralPath $src -Destination $target
}
