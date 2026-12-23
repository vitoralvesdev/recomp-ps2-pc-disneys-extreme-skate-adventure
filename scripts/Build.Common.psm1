function Get-DisneyCMake {
    # 1) CMake do proprio projeto (tools\, incluido no projeto)
    $local = Join-Path (Split-Path $PSScriptRoot -Parent) 'tools\cmake\cmake-4.4.4-windows-x86_64\bin\cmake.exe'
    if (Test-Path -LiteralPath $local -PathType Leaf) { return $local }
    $command = Get-Command cmake.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $programFilesX86 = [Environment]::GetEnvironmentVariable('ProgramFiles(x86)')
    if ($programFilesX86) {
        $vswhere = Join-Path $programFilesX86 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
            $install = & $vswhere -latest -products '*' -property installationPath
            if ($install) {
                $bundled = Join-Path $install 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
                if (Test-Path -LiteralPath $bundled -PathType Leaf) { return $bundled }
            }
        }
    }

    throw 'CMake 3.21+ não foi encontrado. Instale o CMake ou o componente CMake do Visual Studio e tente novamente.'
}

function Write-DisneyProgress {
    param([ValidateRange(0, 100)][int]$Percent, [Parameter(Mandatory)][string]$Message)
    $singleLine = $Message.Replace("`r", ' ').Replace("`n", ' ')
    Write-Output "[DISNEY_PROGRESS] $Percent $singleLine"
}

Export-ModuleMember -Function Get-DisneyCMake, Write-DisneyProgress
