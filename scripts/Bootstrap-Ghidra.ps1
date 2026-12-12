# Obtem o JDK e o Ghidra fixados em tools\ (ignorado pelo git), verificando o SHA-256.
# Sem parametros: reutiliza o que ja existe. Nada e instalado fora do repositorio.
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$toolsRoot = Join-Path $projectRoot 'tools'

$pacotes = @(
    @{
        Nome   = 'JDK 21 (Temurin)'
        Pasta  = Join-Path $toolsRoot 'jdk-21'
        Marca  = 'bin\java.exe'
        Url    = 'https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.13.1%2B2/OpenJDK21U-jdk_x64_windows_hotspot_21.0.13.1_2.zip'
        Sha256 = 'bbebea1469996b276683c9299c227b294f85c847039c82633218186a4ad4fbf2'
    },
    @{
        Nome   = 'Ghidra 12.1.4'
        Pasta  = Join-Path $toolsRoot 'ghidra-12.1.4'
        Marca  = 'support\analyzeHeadless.bat'
        Url    = 'https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.1.4_build/ghidra_12.1.4_PUBLIC_20260921.zip'
        Sha256 = 'ddac49f903da9d5bac833e5cc79395098b9c33cfd3279be5f31bd00387d2d4db'
    }
)

New-Item -ItemType Directory -Force -Path $toolsRoot | Out-Null
foreach ($p in $pacotes) {
    if (Test-Path -LiteralPath (Join-Path $p.Pasta $p.Marca) -PathType Leaf) {
        Write-Output "$($p.Nome) já está em $($p.Pasta)."
        continue
    }
    if (Test-Path -LiteralPath $p.Pasta) {
        throw "A pasta '$($p.Pasta)' existe mas está incompleta; ela foi preservada. Apague-a manualmente para refazer."
    }
    $zip = Join-Path $toolsRoot ([IO.Path]::GetFileName(([Uri]$p.Url).LocalPath))
    $extra = Join-Path $toolsRoot ("extraindo-" + [guid]::NewGuid().ToString('N'))
    try {
        Write-Output "Baixando $($p.Nome)..."
        Invoke-WebRequest -Uri $p.Url -OutFile $zip -UseBasicParsing
        $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
        if ($hash -ne $p.Sha256.ToUpperInvariant()) {
            throw "SHA-256 inesperado para $($p.Nome): $hash"
        }
        Expand-Archive -LiteralPath $zip -DestinationPath $extra
        $itens = @(Get-ChildItem -LiteralPath $extra)
        $origem = if ($itens.Count -eq 1 -and $itens[0].PSIsContainer) { $itens[0].FullName } else { $extra }
        Move-Item -LiteralPath $origem -Destination $p.Pasta
        Write-Output "$($p.Nome) pronto em $($p.Pasta)."
    } finally {
        Remove-Item -LiteralPath $zip -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath $extra -Recurse -Force -ErrorAction SilentlyContinue
    }
}
