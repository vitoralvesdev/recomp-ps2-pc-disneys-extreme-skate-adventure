# Abre o jogo direto pelo runtime, com o mesmo ambiente que o launcher usa por padrao
# (GPU, vblank nativo, escala 1x), e grava o log completo em analysis\save-test.log.
# Ao fechar o jogo, extrai as linhas do memory card para analysis\save-test-mc.txt.
#
# Uso: na raiz do repositorio, rode
#   powershell -ExecutionPolicy Bypass -File scripts\Testar-Save.ps1
# No jogo: tela de saves -> Quadrado no "DAMAGED FILE!" -> "Create new" -> feche o jogo.

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root

$runtime = Join-Path $root 'runtime\DisneySkateRuntime.exe'
$elf = 'original/extracted/SLUS_206.07'
if (-not (Test-Path -LiteralPath $runtime)) { throw "Runtime ausente: $runtime" }
if (-not (Test-Path -LiteralPath (Join-Path $root $elf))) { throw "ELF ausente: $elf" }
if (Get-Process -Name DisneySkateRuntime -ErrorAction SilentlyContinue) {
    throw 'O jogo ja esta aberto. Feche-o antes de rodar este script.'
}

$analysis = Join-Path $root 'analysis'
New-Item -ItemType Directory -Force -Path $analysis | Out-Null
$log = Join-Path $analysis 'save-test.log'
$summary = Join-Path $analysis 'save-test-mc.txt'

$env:DISNEY_RENDERER = 'gpu'
$env:DISNEY_NATIVE_VBLANK = '1'
$env:PS2X_GS_HW_SCALE = '1'
$env:PS2X_GS_DIRECT_PRESENT = '0'
Remove-Item Env:DISNEY_SAVE_ROOT -ErrorAction SilentlyContinue

Write-Host "Abrindo o jogo. Log: $log"
Write-Host 'Na tela de saves: apague o "DAMAGED FILE!" (Quadrado), tente "Create new" e feche o jogo.'
& cmd.exe /d /c "`"$runtime`" $elf > `"$log`" 2>&1"
Write-Host "Jogo encerrado (codigo $LASTEXITCODE)."

$text = [IO.File]::ReadAllText($log)
$lines = [regex]::Matches($text, '\[mc-req\][^\r\n\[]*|\[mc-diag\][^\r\n]*|\[MC\][^\r\n\[]*|\[native-save\][^\r\n]*') |
    ForEach-Object { $_.Value.Trim() } |
    Where-Object { $_ -notmatch '^\[MC\] (GetInfo port=0 type=2 free=8192 format=1 result=0|Sync cmd=1 result=0)$' -and
                   $_ -notmatch '^\[mc-req\] GetInfo' }
$lines | Set-Content -Encoding utf8 -Path $summary
Write-Host "Resumo do memory card ($($lines.Count) linhas): $summary"
$lines | Select-Object -Last 60
