param(
    [switch]$SomenteExportar,
    [string]$Projeto = 'IopRom32',
    [string]$Linguagem = 'MIPS:LE:32:default',
    [string]$Modulos = "$PSScriptRoot\..\analysis\iop-rom\modules",
    [string]$Saida = "$PSScriptRoot\..\analysis\iop-rom\decompiled"
)
$ErrorActionPreference = 'Stop'
$raiz = Split-Path $PSScriptRoot -Parent
$env:JAVA_HOME = 'C:\Program Files\Java\jdk-23'
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
$headless = 'C:\Users\vitor\OneDrive\Documentos\ChatGPT\REA\tools\ghidra-12.1.4\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat'
if (!(Test-Path -LiteralPath $headless)) { throw 'Ghidra (analyzeHeadless.bat) nao encontrado' }
if (!(Test-Path -LiteralPath $Modulos -PathType Container)) { throw "diretorio de modulos ausente: $Modulos" }
$Modulos = (Resolve-Path -LiteralPath $Modulos).Path
$dirProjeto = (Resolve-Path -LiteralPath (Split-Path $Modulos -Parent)).Path
New-Item -ItemType Directory -Force -Path $Saida | Out-Null
$Saida = (Resolve-Path -LiteralPath $Saida).Path
$contagem = (Get-ChildItem -LiteralPath $Modulos -Filter *.elf).Count
Write-Host "[iop-rom] $contagem modulos ELF; Ghidra -> $Saida"
if ($SomenteExportar) {
    & $headless $dirProjeto $Projeto -process /modules -recursive -noanalysis -keepAnalysis `
        -scriptPath "$PSScriptRoot" -postScript ps2_export_program.java $Saida `
        -log "$dirProjeto\export.log"
} else {
    & $headless $dirProjeto $Projeto -import $Modulos -processor $Linguagem -cspec default `
        -scriptPath "$PSScriptRoot" -postScript ps2_export_program.java $Saida `
        -log "$dirProjeto\headless-32.log"
}
if ($LASTEXITCODE -ne 0) { throw "Falha na analise Ghidra (codigo $LASTEXITCODE); consulte analysis\iop-rom\headless.log" }
