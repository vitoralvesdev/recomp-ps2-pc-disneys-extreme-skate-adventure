param([Parameter(Mandatory=$true)][string]$ElfPath)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot\Ghidra.Common.ps1"
$headless = Initialize-Ghidra
if (!(Test-Path -LiteralPath $ElfPath -PathType Leaf)) { throw 'ELF nao encontrado' }
New-Item -ItemType Directory -Force -Path "$projectRoot\analysis" | Out-Null
& $headless "$projectRoot\analysis" DisneySkate -import $ElfPath -log "$projectRoot\analysis\ghidra.log"
if ($LASTEXITCODE -ne 0) { throw 'Falha na analise Ghidra; consulte o log' }

