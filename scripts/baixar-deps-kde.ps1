# Guarda no computador uma cópia dos pacotes públicos do KDE que as builds do Nanquim usam, para
# subir no release "deps-kde" do repositório. O servidor do KDE recusa as máquinas do GitHub
# (erro 403) desde 22/12/2026, mas atende um computador comum.
#
# Rodar no PowerShell do Windows (sem administrador, sem instalar nada), trocando RAMO por main ou pelo ramo atual:
#   irm https://raw.githubusercontent.com/isaiasdaniel290308-bot/Nanquim/RAMO/scripts/baixar-deps-kde.ps1 | iex
#
# Só baixa de invent.kde.org e só escreve em Downloads\Nanquim-deps-kde. Parou no meio? É só rodar
# de novo: o que já veio inteiro não é baixado outra vez.
#
# A primeira lista de pacotes é a da última build boa de cada sistema (Android 196, Windows 11). O que
# um pacote novo pedir a mais entra sozinho, pela ficha dele.

& {
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$servidor = 'https://invent.kde.org'
$releases = 'https://github.com/isaiasdaniel290308-bot/Nanquim/releases'
$pasta = Join-Path $env:USERPROFILE 'Downloads\Nanquim-deps-kde'
$teste = [bool]$env:NANQUIM_DEPS_TESTE
if ($teste) { $servidor = $env:NANQUIM_DEPS_TESTE; $pasta = $env:NANQUIM_DEPS_PASTA }

$comuns = 'boost brotli eigen3 exiv2 expat extra_cmake_modules ffmpeg fftw3 flac fontconfig freetype fribidi gettext ' +
    'giflib gsl highway icu imath immer jpeg jpegxl json_c karchive kcompletion kconfig kcoreaddons kguiaddons ki18n ' +
    'kimageformats kitemmodels kitemviews kwidgetsaddons kwindowsystem lager lame lcms2 libaom libogg libtheora ' +
    'libvorbis mlt mypaint openexr openh264 openjpeg openssl opus png qt quazip sdl2 seexpr tiff unibreak vpx webp ' +
    'xsimd zlib zug'
$sistemas = @(
    @{ nome = 'android'; projeto = 'teams%2Fci-artifacts%2Fkrita-android-arm64-v8a'
       pacotes = "$comuns libintl-lite libunwindstack-ndk" },
    @{ nome = 'windows'; projeto = 'teams%2Fci-artifacts%2Fkrita-windows'
       pacotes = "$comuns dlfcn_win32 drmingw googleangle gperf iconv icoutils kdcraw libde265 libheif libraw libx265 " +
           'libx265_10bit libx265_12bit lzma ocio patch pkgconfig poppler pyqt-builder pyqt5 pyqt5-sip python sip vpl' }
)

$curl = Join-Path $env:SystemRoot 'System32\curl.exe'
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'

function Tamanho([double]$bytes) {
    if ($bytes -ge 1GB) { return ('{0:N1} GB' -f ($bytes / 1GB)) }
    return ('{0:N0} MB' -f [math]::Max(1, $bytes / 1MB))
}

# Baixa para um arquivo provisório e só dá o nome certo quando veio inteiro
function Baixar([string]$url, [string]$destino, [bool]$grande = $false) {
    $parcial = "$destino.parcial"
    for ($vez = 1; $vez -le 3; $vez++) {
        $opcoes = @('-L', '--fail', '--retry', '4', '--retry-delay', '5', '--connect-timeout', '30', '-o', $parcial)
        if ($grande) { $opcoes += @('-#', '-C', '-') } else { $opcoes += @('-sS') }
        & $curl @opcoes $url
        if ($LASTEXITCODE -eq 0) {
            Move-Item -LiteralPath $parcial -Destination $destino -Force
            return $true
        }
        # 33 e 22: o servidor não continua um arquivo pela metade; começa ele de novo
        if (($LASTEXITCODE -eq 33 -or $LASTEXITCODE -eq 22) -and (Test-Path -LiteralPath $parcial)) {
            Remove-Item -LiteralPath $parcial -Force
        }
        Start-Sleep -Seconds 3
    }
    return $false
}

function LerJson([string]$arquivo) {
    return ([IO.File]::ReadAllText($arquivo) | ConvertFrom-Json)
}

function Gzip([string]$arquivo) {
    $f = [IO.File]::OpenRead($arquivo)
    try { return ($f.ReadByte() -eq 0x1f -and $f.ReadByte() -eq 0x8b) } finally { $f.Dispose() }
}

New-Item -ItemType Directory -Force -Path $pasta | Out-Null
try { Start-Transcript -Path (Join-Path $pasta 'registro.txt') -Force | Out-Null } catch { }

try {
    foreach ($programa in $curl, $tar) {
        if (-not (Test-Path -LiteralPath $programa)) { throw "Falta $programa. Ele vem com o Windows 10 (1803) ou mais novo." }
    }
    $enviar = Join-Path $pasta 'para-enviar'
    $tmp = Join-Path $pasta 'tmp'
    foreach ($p in $enviar, $tmp) { New-Item -ItemType Directory -Force -Path $p | Out-Null }
    Get-ChildItem -LiteralPath $enviar -File | Remove-Item -Force

    Write-Host ''
    Write-Host '1 de 4  Scripts do KDE' -ForegroundColor Cyan
    $scripts = Join-Path $pasta 'scripts'
    New-Item -ItemType Directory -Force -Path $scripts | Out-Null
    foreach ($repo in 'krita-deps-management', 'krita-ci-utilities') {
        $alvo = Join-Path $scripts "$repo.tar.gz"
        $veio = $false
        foreach ($url in "$servidor/packaging/$repo/-/archive/master/$repo-master.tar.gz",
                         "$servidor/api/v4/projects/packaging%2F$repo/repository/archive.tar.gz?sha=master") {
            if ((Baixar $url $alvo) -and (Gzip $alvo)) { $veio = $true; break }
        }
        if (-not $veio) { throw "O servidor do KDE não entregou $repo." }
        Write-Host "   ok  $repo"
    }

    Write-Host ''
    Write-Host '2 de 4  Vendo quais pacotes são precisos (uns minutos)' -ForegroundColor Cyan
    $fila = New-Object Collections.ArrayList
    foreach ($s in $sistemas) {
        $api = "$servidor/api/v4/projects/$($s.projeto)/packages"
        $destino = Join-Path $pasta $s.nome
        New-Item -ItemType Directory -Force -Path $destino | Out-Null

        # a versão mais nova de cada pacote em cada ramo ("ramo-carimbo")
        $catalogo = @{}
        for ($pagina = 1; $pagina -le 400; $pagina++) {
            $arquivo = Join-Path $tmp 'pagina.json'
            if (-not (Baixar "${api}?per_page=100&page=$pagina" $arquivo)) { throw "O servidor do KDE não entregou a lista de pacotes ($($s.nome), página $pagina)." }
            $itens = LerJson $arquivo
            $quantos = 0
            foreach ($p in $itens) {
                $quantos++
                $corte = $p.version.LastIndexOf('-')
                $carimbo = [int64]0
                if ($corte -lt 1 -or -not [int64]::TryParse($p.version.Substring($corte + 1), [ref]$carimbo)) { continue }
                $chave = "$($p.name)|$($p.version.Substring(0, $corte))"
                if (-not $catalogo.ContainsKey($chave) -or $catalogo[$chave].carimbo -lt $carimbo) {
                    $catalogo[$chave] = @{ id = $p.id; nome = $p.name; versao = $p.version; ramo = $p.version.Substring(0, $corte); carimbo = $carimbo }
                }
            }
            if ($quantos -lt 100) { break }
        }

        $abertos = New-Object Collections.Queue
        foreach ($n in $s.pacotes.Split(' ')) { $abertos.Enqueue(@("ext_$n", 'master')) }
        $vistos = @{}
        while ($abertos.Count) {
            $nome, $ramo = $abertos.Dequeue()
            if ($vistos.ContainsKey($nome)) { continue }
            $vistos[$nome] = $true
            $p = $catalogo["$nome|$($ramo.Replace('/', '-'))"]
            if (-not $p) { $p = $catalogo["$nome|master"] }
            if (-not $p) { Write-Host "   aviso: $nome ($ramo) não existe mais no servidor ($($s.nome))" -ForegroundColor Yellow; continue }

            $base = Join-Path $destino "$nome-$($p.ramo)"
            $url = "$api/generic/$nome/$($p.versao)"
            # a ficha antiga só vale se for desta versão; senão o pacote também é velho
            if ((Test-Path -LiteralPath "$base.json") -and [int64](LerJson "$base.json").timestamp -ne $p.carimbo) {
                Remove-Item -LiteralPath "$base.json", "$base.tar", "$base.tar.parcial" -Force -ErrorAction SilentlyContinue
            }
            if (-not (Test-Path -LiteralPath "$base.json") -and -not (Baixar "$url/metadata.json" "$base.json")) { throw "O servidor do KDE não entregou a ficha de $nome." }
            $ficha = LerJson "$base.json"
            if ($ficha.dependencies) {
                foreach ($d in $ficha.dependencies.PSObject.Properties) { $abertos.Enqueue(@($d.Name, [string]$d.Value)) }
            }

            $bytes = [int64]0; $sha = ''
            $arquivo = Join-Path $tmp 'arquivos.json'
            if (Baixar "$api/$($p.id)/package_files?per_page=100" $arquivo) {
                foreach ($f in (LerJson $arquivo)) { if ($f.file_name -eq 'archive.tar') { $bytes = [int64]$f.size; $sha = [string]$f.file_sha256 } }
            }
            [void]$fila.Add([pscustomobject]@{ sistema = $s.nome; nome = $nome; versao = $p.versao; url = "$url/archive.tar"; destino = "$base.tar"; bytes = $bytes; sha256 = $sha })
        }
        Write-Host "   ok  $($s.nome): $(@($fila | Where-Object { $_.sistema -eq $s.nome }).Count) pacotes"
    }

    $faltam = @($fila | Where-Object { -not (Test-Path -LiteralPath $_.destino) })
    $total = [double]($fila | Measure-Object -Property bytes -Sum).Sum
    $resto = [double]($faltam | Measure-Object -Property bytes -Sum).Sum
    $livre = [double](Get-PSDrive -Name ([IO.Path]::GetPathRoot($pasta).Substring(0, 1))).Free
    $preciso = $resto + $total
    Write-Host ''
    Write-Host "   Para baixar: $(Tamanho $resto) ($($faltam.Count) pacotes)"
    Write-Host "   Espaço que vai usar: até $(Tamanho $preciso) (você tem $(Tamanho $livre) livres)"
    Write-Host "   Pasta: $pasta"
    if ($livre -lt $preciso + 1GB) { throw "Pouco espaço livre no disco: precisa de uns $(Tamanho ($preciso + 1GB))." }
    if (-not $teste) {
        $r = Read-Host '   Aperte Enter para baixar, ou digite N e Enter para parar'
        if ($r -match '^\s*[nN]') { Write-Host '   Certo, parei aqui. Nada foi enviado.'; return }
    }

    Write-Host ''
    Write-Host '3 de 4  Baixando' -ForegroundColor Cyan
    $n = 0
    foreach ($p in $faltam) {
        $n++
        Write-Host "   $n de $($faltam.Count)  $($p.sistema)  $($p.nome)  $(if ($p.bytes) { Tamanho $p.bytes })"
        $certo = $false
        for ($vez = 1; $vez -le 2 -and -not $certo; $vez++) {
            if (-not (Baixar $p.url $p.destino $true)) { throw "Não consegui baixar $($p.nome). Rode de novo: continua de onde parou." }
            $certo = -not $p.sha256 -or (Get-FileHash -LiteralPath $p.destino -Algorithm SHA256).Hash -eq $p.sha256
            if (-not $certo) { Remove-Item -LiteralPath $p.destino -Force }
        }
        if (-not $certo) { throw "$($p.nome) chegou estragado duas vezes. Rode de novo daqui a pouco." }
    }

    Write-Host ''
    Write-Host '4 de 4  Juntando em poucos arquivos (uns minutos)' -ForegroundColor Cyan
    $fila | Sort-Object sistema, nome | ForEach-Object { "$($_.sistema) $($_.nome) $($_.versao) $($_.sha256)" } |
        Set-Content -LiteralPath (Join-Path $scripts 'lista.txt') -Encoding ASCII
    & $tar -czf (Join-Path $enviar 'kde-scripts.tar.gz') -C $scripts 'krita-deps-management.tar.gz' 'krita-ci-utilities.tar.gz' 'lista.txt'
    if ($LASTEXITCODE -ne 0) { throw 'Não consegui juntar os scripts.' }
    foreach ($s in $sistemas) {
        # o GitHub aceita até 2 GB por arquivo
        $volumes = New-Object Collections.ArrayList
        $atual = New-Object Collections.ArrayList
        $soma = [double]0
        foreach ($p in ($fila | Where-Object { $_.sistema -eq $s.nome })) {
            $b = (Get-Item -LiteralPath $p.destino).Length
            if ($atual.Count -and $soma + $b -gt 1.8e9) { [void]$volumes.Add($atual); $atual = New-Object Collections.ArrayList; $soma = 0 }
            $soma += $b
            [void]$atual.Add([IO.Path]::GetFileName($p.destino))
            [void]$atual.Add([IO.Path]::GetFileNameWithoutExtension($p.destino) + '.json')
        }
        if ($atual.Count) { [void]$volumes.Add($atual) }
        for ($v = 0; $v -lt $volumes.Count; $v++) {
            $nome = "kde-$($s.nome)-$($v + 1).tar.gz"
            $itens = [string[]]$volumes[$v].ToArray()
            & $tar -czf (Join-Path $enviar $nome) -C (Join-Path $pasta $s.nome) @itens
            if ($LASTEXITCODE -ne 0) { throw "Não consegui juntar $nome." }
        }
    }

    Write-Host ''
    Write-Host 'Pronto! Falta só enviar estes arquivos:' -ForegroundColor Green
    foreach ($f in (Get-ChildItem -LiteralPath $enviar -File)) {
        Write-Host "   $($f.Name)  $(Tamanho $f.Length)"
        if ($f.Length -ge 2GB) { Write-Host '   aviso: passou de 2 GB, o GitHub não aceita. Me mande o registro.txt.' -ForegroundColor Yellow }
    }
    Write-Host ''
    Write-Host 'Abri a pasta "para-enviar" e a página do GitHub.'
    Write-Host 'Arraste todos os arquivos da pasta para a caixa "Attach binaries", espere as barras'
    Write-Host 'chegarem ao fim e aperte o botão verde no fim da página.'
    if (-not $teste) {
        # a primeira vez cria o release com tudo preenchido; depois, só troca os arquivos dele
        $existe = (& $curl -s -L -o NUL -w '%{http_code}' "$releases/tag/deps-kde") -eq '200'
        $nota = 'Cópia, sem alteração, dos scripts e pacotes de dependências do Krita que as builds do Nanquim usam. ' +
            'Não é para instalar. Receitas e fontes: https://invent.kde.org/packaging/krita-deps-management'
        $novo = "$releases/new?tag=deps-kde&target=main&prerelease=1&title=" +
            [uri]::EscapeDataString('Dependências do Krita (uso das builds)') + '&body=' + [uri]::EscapeDataString($nota)
        Start-Process explorer.exe $enviar
        Start-Process $(if ($existe) { "$releases/edit/deps-kde" } else { $novo })
    }
} catch {
    Write-Host ''
    Write-Host "Parou: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host "Se repetir, me mande o arquivo $(Join-Path $pasta 'registro.txt')"
    if ($teste) { throw }
} finally {
    try { Stop-Transcript | Out-Null } catch { }
}
}
