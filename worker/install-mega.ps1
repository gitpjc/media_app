# Optional local MVSep Mega 53 v1. Install only on explicit request.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$target = Join-Path $root 'dist/models'
$release = 'https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/download/v1.0.21/mvsep_mega_model_bs_roformer_53_stems'
$repo = 'https://raw.githubusercontent.com/ZFTurbo/Music-Source-Separation-Training/749d161cc8ab3095a9ee2d3c289f2e44a474c57c'
New-Item -ItemType Directory -Force -Path $target | Out-Null
function Get-MegaAsset($name, $url, $hash) {
    $path = Join-Path $target $name
    if ((Test-Path -LiteralPath $path) -and (Get-FileHash -LiteralPath $path).Hash -eq $hash) { return }
    $temp = "$path.part"
    curl.exe -fLsS --retry 2 -o $temp $url
    if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $temp).Hash -ne $hash) { throw "Could not verify $name" }
    Move-Item -LiteralPath $temp -Destination $path -Force
}
Get-MegaAsset 'mega.yaml' "$release.yaml" '7e198062a251587088adb91215a4f44ab59e67bd62fcc805cf54d6e7dfc51103'
Get-MegaAsset 'mega.ckpt' "${release}_v1.ckpt" 'c62820893bbf86d4e734f966bd142d9157cfc8bb8e79e9d8f9ea553f3ff3519f'
Get-MegaAsset 'bs_roformer.original' "$repo/models/bs_roformer/bs_roformer.py" 'a6f670325cdb8a7a212914f62602119b23eb888df9bcfe4a85f9be74728b3ef4'
# Reuse the local attention module and omit the optional runtime type checker.
$source = [IO.File]::ReadAllText("$target/bs_roformer.original")
$source = $source.Replace('from models.bs_roformer.attend import Attend','from attend import Attend')
$source = $source.Replace('from beartype.typing import','from typing import')
$source = $source.Replace('from beartype import beartype','def beartype(fn): return fn')
[IO.File]::WriteAllText("$target/bs_roformer.py", $source)
