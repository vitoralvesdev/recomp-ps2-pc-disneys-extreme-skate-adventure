# Confere TODAS as ferramentas do projeto, que ficam dentro de tools\ (ignorada pelo git, copiada junto com a pasta do projeto):
# CMake, 7-Zip, Neversoft Multitool, JDK 25, Ghidra 12.1.4, REA (servidor MCP) e o checkout do PS2Recomp (com o patch do port aplicado).
# NADA e baixado da internet: o projeto e autossuficiente. Para continuar em outro PC, copie a pasta do projeto INTEIRA (com tools\).
# Pre-requisitos fora do projeto: Windows 10/11, PowerShell 5.1+, Git for Windows e o compilador C++ (Visual Studio Build Tools).
# Uso: powershell -NoProfile -ExecutionPolicy Bypass -File scripts\Bootstrap-Tools.ps1
$ErrorActionPreference = 'Stop'
$raiz = Split-Path $PSScriptRoot -Parent
$itens = @(
    @{ Nome = 'CMake 4.4.4';                  Marca = 'tools\cmake\cmake-4.4.4-windows-x86_64\bin\cmake.exe' },
    @{ Nome = '7-Zip';                        Marca = 'tools\7-Zip\7z.exe' },
    @{ Nome = 'Neversoft Multitool CLI 1.3.4'; Marca = 'tools\neversoft-multitool-v1.3.4\cli\NeversoftMultitool-Windows-CLI-x64\NeversoftMultitool.exe' },
    @{ Nome = 'JDK 25';                       Marca = 'tools\jdk-25\bin\java.exe' },
    @{ Nome = 'Ghidra 12.1.4';                Marca = 'tools\ghidra-12.1.4\support\analyzeHeadless.bat' },
    @{ Nome = 'REA 6.4.0 (MCP, Node 22+)';    Marca = 'tools\rea\node_modules\rea-agents\scripts\rea.mjs' },
    @{ Nome = 'PS2Recomp';                    Marca = 'tools\PS2Recomp\ps2xRuntime\CMakeLists.txt' }
)
$faltam = New-Object System.Collections.Generic.List[string]
foreach ($i in $itens) {
    if (Test-Path -LiteralPath (Join-Path $raiz $i.Marca) -PathType Leaf) { Write-Output "ok      $($i.Nome)" }
    else { Write-Output "AUSENTE $($i.Nome)  ($($i.Marca))"; $faltam.Add($i.Nome) }
}
if ($faltam.Count) { throw ('Ferramentas ausentes em tools\\: ' + ($faltam -join ', ') + '. Copie a pasta tools\\ de outro PC com o projeto.') }
Write-Output 'Ferramentas do projeto prontas em tools\.'
