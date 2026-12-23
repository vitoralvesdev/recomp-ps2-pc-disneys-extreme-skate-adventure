# Ponto unico para usar Ghidra/JDK (e as demais ferramentas) do projeto. SEMPRE use este arquivo; nao crie outro script para achar o Ghidra.
# Tudo vem de tools\ (conferido por scripts\Bootstrap-Tools.ps1, sem baixar nada); nada depende de instalacao fora da pasta do projeto.
#   . "$PWD\scripts\Ghidra.Common.ps1"; $h = Initialize-Ghidra      # devolve analyzeHeadless.bat e ajusta JAVA_HOME/PATH
#   Invoke-GhidraHeadless -Script Dec.java -ScriptArgs 0x1a3ba0     # roda um script Java no projeto Ghidra do jogo (veja scripts\Ghidra-Script.ps1)
function Initialize-Ghidra {
    $raiz = Split-Path $PSScriptRoot -Parent
    $headless = Join-Path $raiz 'tools\ghidra-12.1.4\support\analyzeHeadless.bat'
    $headlessReal = $headless
    $jdkHome = Join-Path $raiz 'tools\jdk-25'
    if (-not ((Test-Path -LiteralPath $headless) -and (Test-Path -LiteralPath (Join-Path $jdkHome 'bin\java.exe')))) {
        & (Join-Path $PSScriptRoot 'Bootstrap-Tools.ps1') 
    }
    if (-not ((Test-Path -LiteralPath $headless) -and (Test-Path -LiteralPath (Join-Path $jdkHome 'bin\java.exe')))) {
        throw 'Ghidra ou JDK ausente em tools\ mesmo depois do Bootstrap-Tools.ps1.'
    }
    $env:JAVA_HOME = $jdkHome
    # Configuracoes do usuario do Ghidra tambem ficam no projeto (nada em %APPDATA% do PC).
    $dados = Join-Path $raiz 'tools\ghidra-user'
    New-Item -ItemType Directory -Force -Path $dados | Out-Null
    $env:APPDATA = $dados
    $env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
    # O log4j do Ghidra quebra (e o println dos scripts some) quando o caminho do Ghidra tem acento, como em 'Área de Trabalho'.
    # Nesse caso o Ghidra e iniciado por uma juncao ASCII (so um atalho de pasta, nada e copiado).
    if ($headless -match '[^\x00-\x7F]') {
        $juncao = Join-Path $env:SystemDrive 'ghidra-disney-link'
        if (-not (Test-Path -LiteralPath $juncao)) {
            New-Item -ItemType Junction -Path $juncao -Target (Join-Path $raiz 'tools\ghidra-12.1.4') | Out-Null
        }
        $headless = Join-Path $juncao 'support\analyzeHeadless.bat'
    }
    return $headless
}

# Roda um script Java do Ghidra (-postScript) no projeto analysis\DisneySkate (somente leitura, sem reanalisar).
#   -Script      nome do .java (procurado em -ScriptDir)
#   -ScriptDir   pasta dos scripts (padrao: ghidra-scripts\ do projeto; o Java deve ser gravado SEM BOM)
#   -ScriptArgs  argumentos do script (por exemplo enderecos em hexadecimal)
#   -Process     programa dentro do projeto (padrao SLUS_206.07)
function Invoke-GhidraHeadless {
    param([Parameter(Mandatory)][string]$Script, [string]$ScriptDir, [string[]]$ScriptArgs = @(), [string]$Process = 'SLUS_206.07', [string]$Project = 'DisneySkate')
    $raiz = Split-Path $PSScriptRoot -Parent
    if (-not $ScriptDir) { $ScriptDir = Join-Path $raiz 'ghidra-scripts' }
    $headless = Initialize-Ghidra
    & $headless (Join-Path $raiz 'analysis') $Project -process $Process -noanalysis -readOnly -scriptPath $ScriptDir -postScript $Script @ScriptArgs
}

# Caminhos das demais ferramentas do projeto (em tools\). Devolve $null se ainda nao foram obtidas.
function Get-DisneyTool {
    param([Parameter(Mandatory)][ValidateSet('cmake', '7z', 'multitool', 'rea')][string]$Nome)
    $raiz = Split-Path $PSScriptRoot -Parent
    $c = switch ($Nome) {
        'cmake' { Join-Path $raiz 'tools\cmake\cmake-4.4.4-windows-x86_64\bin\cmake.exe' }
        'rea' { Join-Path $raiz 'tools\rea\node_modules\rea-agents\scripts\rea.mjs' }  # node <este arquivo> mcp
        '7z' { Join-Path $raiz 'tools\7-Zip\7z.exe' }
        'multitool' { Join-Path $raiz 'tools\neversoft-multitool-v1.3.4\cli\NeversoftMultitool-Windows-CLI-x64\NeversoftMultitool.exe' }
    }
    if (Test-Path -LiteralPath $c -PathType Leaf) { return $c }
    return $null
}
