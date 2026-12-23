# Confere o JDK e o Ghidra que fazem parte do projeto em tools\ (nada e baixado: as pastas ja vem junto com o projeto).
# Se faltar algo, copie a pasta tools\ completa do outro PC; o script diz o que esta ausente.
$ErrorActionPreference = 'Stop'
$toolsRoot = Join-Path (Split-Path $PSScriptRoot -Parent) 'tools'
$itens = @(
    @{ Nome = 'JDK 25 (OpenJDK)'; Marca = 'jdk-25\bin\java.exe' },
    @{ Nome = 'Ghidra 12.1.4';    Marca = 'ghidra-12.1.4\support\analyzeHeadless.bat' }
)
$faltam = @($itens | Where-Object { -not (Test-Path -LiteralPath (Join-Path $toolsRoot $_.Marca) -PathType Leaf) })
foreach ($i in $itens) { if ($faltam -notcontains $i) { Write-Output "$($i.Nome) ok em tools\." } }
if ($faltam) { throw ("Ausente em tools\\: " + (($faltam | ForEach-Object { $_.Nome }) -join ', ') + '. Copie a pasta tools\ inteira de outro PC com o projeto.') }
