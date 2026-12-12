# Uso: . "$PSScriptRoot\Ghidra.Common.ps1"; $headless = Initialize-Ghidra
# Prepara JAVA_HOME/PATH a partir de tools\ (obtendo-os se faltarem) e devolve analyzeHeadless.bat.
function Initialize-Ghidra {
    $raiz = Split-Path $PSScriptRoot -Parent
    $headless = Join-Path $raiz 'tools\ghidra-12.1.4\support\analyzeHeadless.bat'
    $java = Join-Path $raiz 'tools\jdk-21\bin\java.exe'
    if (-not ((Test-Path -LiteralPath $headless) -and (Test-Path -LiteralPath $java))) {
        & (Join-Path $PSScriptRoot 'Bootstrap-Ghidra.ps1')
    }
    if (-not ((Test-Path -LiteralPath $headless) -and (Test-Path -LiteralPath $java))) {
        throw 'Ghidra ou JDK ausente em tools\ mesmo após o Bootstrap-Ghidra.ps1.'
    }
    $env:JAVA_HOME = Join-Path $raiz 'tools\jdk-21'
    $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
    return $headless
}
