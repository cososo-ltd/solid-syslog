<#
.SYNOPSIS
Builds one of the board's BDD targets at the commit under test, flashes it to
the NUCLEO-F767ZI attached to this machine, and runs the BDD scenarios against
the board.

.DESCRIPTION
-Target is mandatory and selects the image: lwip (FreeRTOS + lwIP Raw), cmsis
(CMSIS-RTOS2 + lwIP Sockets), lwip-dualstack and cmsis-dualstack (those two
built for IPv4 and IPv6), cmsis-norflash (cmsis with its store directly on
the flash), plustcp (FreeRTOS-Plus-TCP), zephyr (Zephyr),
zephyr-logger (the logger the Zephyr pack creates from Kconfig) or
zephyr-logger-flash (the same, with its store and its key directly on the
flash, and mutual TLS). Everything below applies to all of them unless it
names one.

Behave runs natively on this machine. Each scenario starts the target by
resetting the board through the ST-LINK's debug probe, and drives it over the
ST-LINK's virtual COM port. Before the first scenario the run checks that the
board's banner names the image requested and the commit checked out here, so a
run cannot pass against a different image.

The image is built in the image CI builds it in, read from
.github/workflows/ci.yml, so Docker must be running. The board's addresses
depend on the network it is cabled to and are not in the repository: give them
here, or in the environment variables the parameters default to. Tracked files
must have no uncommitted changes, because the build marks such an image
"-dirty" and the run refuses it.

The oracle is the OpenTelemetry Collector the Windows runner uses, started for
the run with Bdd/otel/config.vxworks64.yaml. It listens on every interface for
UDP and TCP on the collector port. A scenario that stops the collector to
simulate an outage restarts it from the same config.

Needs STM32CubeCLT, Python with Bdd/requirements.txt and pyserial installed,
Bdd/otel/bin/otelcol-contrib.exe (Bdd/otel/Install-OtelCollector.ps1), and
inbound UDP and TCP on the collector port allowed from the board's network.
A run of lwip-dualstack or cmsis-dualstack also needs UDP and TCP on 5516 and
TCP on 6526 allowed in, for the collector's IPv6 listeners.
Nothing else may hold the collector port, and no other collector may be running,
because both would write Bdd/output/received.jsonl.

The tag filter excludes TLS (@tls) for every image but the Zephyr ones. On
zephyr it excludes only the scenarios that choose a cipher (@cipher). The
two logger images run the scenarios their builds run under QEMU: those tagged
@kconfig_logger, and for zephyr-logger-flash those tagged
@kconfig_logger_store for its AES-GCM policy and @kconfig_logger_tls for
mutual TLS. zephyr-logger leaves out @collector_unknown, which names the
collector by a name the board has no DNS to look up. zephyr-logger-flash
wipes its store and its key before each scenario that uses a store. Each image keeps its store on a medium that survives a reset (a MicroSD card under
lwip and plustcp, a W25Q128 flash under cmsis and cmsis-norflash, and either
under zephyr), so the run wipes it before each scenario that uses a store
(@store). The zephyr image keeps its store on the card unless -StorePath
names another path: /lfs/STORE puts it on the flash. The board has a real-time clock, which the
run sets before the first scenario, so the @rtc scenarios run and the @no_rtc
scenarios do not. A scenario tagged @nucleof767ziwip is waiting on a capability
the board does not have yet.

lwip-dualstack and cmsis-dualstack run the scenarios of
Bdd/features/ipv6_collector.feature and no others. One of them sends over TLS
and carries no tag for the filter to exclude it by. The board reaches the
collector over IPv6 at the link-local address of this machine's interface on
the test network, which the run reads from the interface, so neither end is
given an IPv6 address. Their collector is the one with the TLS listeners,
whose IPv6 listeners the run puts on every interface.

-SkipBuild reuses the image already built, and still flashes it.
-Paths runs only the features given, in behave's syntax, under the same tag
filter.

-SustainedRun runs no scenarios. It sends the given number of messages over
UDP and then as many over TCP, and passes if the collector recorded each one
exactly once, in order, as sent, and with a timestamp no earlier than the
previous one. Runner/sustained_run.py does the work. With -FileStore every
message goes through the file store on the image's medium, which is wiped
first, at a rate the medium is known to sustain. -FileStoreInterval overrides
the image's interval, in seconds, and is how a medium's rate is found.
The zephyr image's interval is its card's, so a run on its flash gives its
own. The logger images have no sustained run: it expects the message the
Common target sends.

.EXAMPLE
.\Run-NucleoF767ziBdd.ps1 -Target lwip -BoardAddress <board address> -CollectorAddress <this machine's address>
.\Run-NucleoF767ziBdd.ps1 -Target cmsis -BoardAddress <board address> -CollectorAddress <this machine's address>
.\Run-NucleoF767ziBdd.ps1 -Target lwip-dualstack -BoardAddress <board address> -CollectorAddress <this machine's address>
.\Run-NucleoF767ziBdd.ps1 -Target cmsis-norflash -BoardAddress <board address> -CollectorAddress <this machine's address>
.\Run-NucleoF767ziBdd.ps1 -Target plustcp -BoardAddress <board address> -CollectorAddress <this machine's address>
.\Run-NucleoF767ziBdd.ps1 -Target zephyr -BoardAddress <board address> -CollectorAddress <this machine's address>
.\Run-NucleoF767ziBdd.ps1 -Target lwip -SkipBuild -Paths Bdd/features/prival.feature
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('lwip', 'lwip-dualstack', 'cmsis', 'cmsis-dualstack', 'cmsis-norflash', 'plustcp', 'zephyr', 'zephyr-logger',
        'zephyr-logger-flash')]
    [string] $Target,
    [string] $BoardAddress = $env:NUCLEO_F767ZI_BOARD_ADDRESS,
    [string] $CollectorAddress = $env:NUCLEO_F767ZI_COLLECTOR_ADDRESS,
    [string] $Netmask = $env:NUCLEO_F767ZI_NETMASK,
    [string] $Gateway = $env:NUCLEO_F767ZI_GATEWAY,
    [string] $SerialPort = $env:NUCLEO_F767ZI_SERIAL_PORT,
    [switch] $SkipBuild,
    [string[]] $Paths = @(),
    [int] $SustainedRun = 0,
    [switch] $FileStore,
    [string] $FileStoreInterval = '',
    [string] $StorePath = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..\..')).Path
$tags = 'not @no_rtc and not @wip and not @nucleof767ziwip and not @host_store and not @host_buffer and not @passthrough'
$collectorPort = 5514
$healthUri = 'http://127.0.0.1:13133/'
# For each image: the image it is built in, as .github/workflows/ci.yml names
# it; the directory it is built in, and its ELF there; the name in its banner;
# the name it sends as its HOSTNAME, where that is not its address; the tags
# of the transports it is run over, and the tag of the scenarios it cannot
# run beyond those no image on the board can; the collector configuration
# under Bdd/otel that has a listener for each of those transports; and the
# seconds a sustained run leaves between file-store messages, which is empty
# for an image with no store. The interval is one the image's store was found
# to keep up with on the medium it uses unless told otherwise. For the flash, docs/roles/flash-store-costs.md has what was
# tried and what was not kept up with.
#
# An image built for IPv4 and IPv6 also names the feature it runs where a run
# names none, which is the one that sends over IPv6.
#
# An image the repository's own CMake builds has a preset and a build target.
# A Zephyr image is a Zephyr application, built by west for a board, with the
# arguments its build adds.
$images = @{
    lwip  = @{ Builder = 'cpputest-freertos-cross'; Preset = 'nucleo-f767zi-lwip'; BuildTarget = 'SolidSyslogBddTargetLwip'
        BuildDirectory = 'build/nucleo-f767zi-lwip'; Elf = 'Bdd/Targets/FreeRtosLwip/SolidSyslogBddTargetLwip.elf'
        Banner = 'FREERTOS_LWIP'; Hostname = ''; With = '@udp or @tcp'; Without = '@tls'; Collector = 'config.vxworks64.yaml'; FileStoreInterval = '0.05'; SustainedRun = $true }
    'lwip-dualstack' = @{ Builder = 'cpputest-freertos-cross'; Preset = 'nucleo-f767zi-lwip-dualstack'; BuildTarget = 'SolidSyslogBddTargetLwip'
        BuildDirectory = 'build/nucleo-f767zi-lwip-dualstack'; Elf = 'Bdd/Targets/FreeRtosLwip/SolidSyslogBddTargetLwip.elf'
        Banner = 'FREERTOS_LWIP'; Hostname = ''; With = '@ipv6'; Without = '@tls'; Collector = 'config.yaml'; FileStoreInterval = '0.05'; SustainedRun = $true
        Ipv6Feature = 'Bdd/features/ipv6_collector.feature' }
    cmsis = @{ Builder = 'cpputest-freertos-cross'; Preset = 'nucleo-f767zi-cmsis-lwip'; BuildTarget = 'SolidSyslogBddTargetCmsis'
        BuildDirectory = 'build/nucleo-f767zi-cmsis-lwip'; Elf = 'Bdd/Targets/CmsisLwip/SolidSyslogBddTargetCmsis.elf'
        Banner = 'CMSIS_LWIP'; Hostname = ''; With = '@udp or @tcp'; Without = '@tls'; Collector = 'config.vxworks64.yaml'; FileStoreInterval = '0.25'; SustainedRun = $true }
    'cmsis-dualstack' = @{ Builder = 'cpputest-freertos-cross'; Preset = 'nucleo-f767zi-cmsis-lwip-dualstack'; BuildTarget = 'SolidSyslogBddTargetCmsis'
        BuildDirectory = 'build/nucleo-f767zi-cmsis-lwip-dualstack'; Elf = 'Bdd/Targets/CmsisLwip/SolidSyslogBddTargetCmsis.elf'
        Banner = 'CMSIS_LWIP'; Hostname = ''; With = '@ipv6'; Without = '@tls'; Collector = 'config.yaml'; FileStoreInterval = '0.25'; SustainedRun = $true
        Ipv6Feature = 'Bdd/features/ipv6_collector.feature' }
    'cmsis-norflash' = @{ Builder = 'cpputest-freertos-cross'; Preset = 'nucleo-f767zi-cmsis-lwip-norflash'; BuildTarget = 'SolidSyslogBddTargetCmsis'
        BuildDirectory = 'build/nucleo-f767zi-cmsis-lwip-norflash'; Elf = 'Bdd/Targets/CmsisLwip/SolidSyslogBddTargetCmsis.elf'
        Banner = 'CMSIS_LWIP_NOR_FLASH'; Hostname = ''; With = '@udp or @tcp'; Without = '@tls'; Collector = 'config.vxworks64.yaml'; FileStoreInterval = '0.05'; SustainedRun = $true }
    plustcp = @{ Builder = 'cpputest-freertos-cross'; Preset = 'nucleo-f767zi-plustcp'; BuildTarget = 'SolidSyslogBddTarget'
        BuildDirectory = 'build/nucleo-f767zi-plustcp'; Elf = 'Bdd/Targets/FreeRtos/SolidSyslogBddTarget.elf'
        Banner = 'FREERTOS_PLUSTCP'; Hostname = ''; With = '@udp or @tcp'; Without = '@tls'; Collector = 'config.vxworks64.yaml'; FileStoreInterval = '0.05'; SustainedRun = $true }
    zephyr = @{ Builder = 'zephyr'; Preset = ''; BuildTarget = ''
        BuildDirectory = 'build/zephyr-nucleo-f767zi'; Elf = 'zephyr/zephyr.elf'
        Banner = 'ZEPHYR'; Hostname = 'zephyr-bdd-target'; With = '@udp or @tcp or @tls or @mtls or @isolated_caller'; Without = '@cipher'; Collector = 'config.yaml'; FileStoreInterval = '0.05'; SustainedRun = $true
        Application = 'Bdd/Targets/Zephyr'; WestArguments = '' }
    'zephyr-logger' = @{ Builder = 'zephyr'; Preset = ''; BuildTarget = ''
        BuildDirectory = 'build/zephyr-logger-nucleo-f767zi'; Elf = 'zephyr/zephyr.elf'
        Banner = 'ZEPHYR_LOGGER'; Hostname = 'zephyr-bdd-target'; With = '@kconfig_logger'; Without = '@cipher or @collector_unknown'; Collector = 'config.yaml'; FileStoreInterval = ''; SustainedRun = $false
        Application = 'Bdd/Targets/ZephyrLogger'; WestArguments = '' }
    'zephyr-logger-flash' = @{ Builder = 'zephyr'; Preset = ''; BuildTarget = ''
        BuildDirectory = 'build/zephyr-logger-flash-nucleo-f767zi'; Elf = 'zephyr/zephyr.elf'
        Banner = 'ZEPHYR_LOGGER_FLASH'; Hostname = 'zephyr-bdd-target'; With = '(@kconfig_logger_store and not @hmac) or (@kconfig_logger_tls and @mtls)'; Without = '@cipher'; Collector = 'config.yaml'; FileStoreInterval = ''; SustainedRun = $false
        Application = 'Bdd/Targets/ZephyrLogger'
        WestArguments = "'-DEXTRA_CONF_FILE=store-flash.conf;store-flash-nucleo-f767zi.conf;tls.conf;mtls.conf;tls-nucleo-f767zi.conf' -DEXTRA_DTC_OVERLAY_FILE=store-flash-nucleo-f767zi.overlay" }
}
$zephyrBoard = 'nucleo_f767zi'
$preset = $images[$Target].Preset
$buildTarget = $images[$Target].BuildTarget
$buildDirectory = $images[$Target].BuildDirectory
$image = "$buildDirectory/$($images[$Target].Elf)"
$tags += " and ($($images[$Target].With)) and not ($($images[$Target].Without))"
$dualStack = $images[$Target].ContainsKey('Ipv6Feature')
if ($Paths.Count -eq 0)
    {
    $Paths = if ($dualStack) { @($images[$Target].Ipv6Feature) } else { @('Bdd/features') }
    }
# The tree's path inside the build container, which the CMake cache records.
$mount = '/workspaces/solid-syslog'
# Environment the run sets for the steps, restored when it ends. Left set,
# BDD_TARGET would send a later run that names no target to this board, and
# the serial port would override detection after the board has moved ports.
$runEnvironment = @('BDD_TARGET', 'BDD_TARGET_HOSTNAME', 'NUCLEO_F767ZI_SERIAL_PORT', 'NUCLEO_F767ZI_BUILD_DIR', 'NUCLEO_F767ZI_IMAGE',
    'NUCLEO_F767ZI_STORE_PATH', 'NUCLEO_F767ZI_CONSOLE_RECORD', 'STM32_PROGRAMMER_CLI', 'ORACLE_FORMAT', 'RECEIVED_LOG',
    'VXWORKS64_COLLECTOR_PORT', 'OTELCOL_CONFIG', 'OTELCOL_LISTEN_HOST', 'OTELCOL_TCP_PORTS', 'BDD_ADDRESSING',
    'OTELCOL_IPV6_LISTEN_HOST', 'NUCLEO_F767ZI_COLLECTOR_IPV6_ADDRESS')

# STM32CubeCLT's installer puts the programmer on PATH. A shell opened before
# the install, or one that does not inherit the machine's PATH, needs the
# fallback.
function Find-Programmer
    {
    $onPath = Get-Command 'STM32_Programmer_CLI' -ErrorAction SilentlyContinue
    if ($onPath)
        {
        return $onPath.Source
        }
    $installed = @(Get-Item 'C:\ST\STM32CubeCLT_*\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe' -ErrorAction SilentlyContinue |
        Sort-Object FullName)
    if ($installed.Count -eq 0)
        {
        throw 'STM32_Programmer_CLI was not found on PATH or under C:\ST; install STM32CubeCLT.'
        }
    $installed[-1].FullName
    }

# The ST-LINK's virtual COM port, by ST's USB vendor id.
function Find-SerialPort
    {
    $found = @(& python -c "from serial.tools import list_ports; print('\n'.join(port.device for port in list_ports.comports() if port.vid == 0x0483))")
    if (($LASTEXITCODE -ne 0) -or ($found.Count -ne 1) -or (-not $found[0]))
        {
        throw "Expected one ST-LINK virtual COM port and found $($found.Count); name the board's with -SerialPort."
        }
    $found[0]
    }

# The address the board reaches this machine at over IPv6: the link-local one
# of the interface holding the address the image was built to reach the
# collector at. Windows writes it with its own name for the interface after a
# "%", which means nothing to the board.
function Find-CollectorIpv6Address
    {
    $cache = Get-Content -Raw -LiteralPath "$buildDirectory/CMakeCache.txt"
    if ($cache -notmatch '(?m)^SOLIDSYSLOG_BDD_BOARD_ORACLE:\w+=(\S+)')
        {
        throw "SOLIDSYSLOG_BDD_BOARD_ORACLE was not found in $buildDirectory/CMakeCache.txt"
        }
    $collectorAddress = $Matches[1]
    $held = @(Get-NetIPAddress -IPAddress $collectorAddress -ErrorAction SilentlyContinue)
    if ($held.Count -ne 1)
        {
        throw "The image reaches the collector at $collectorAddress, which is not an address of this machine."
        }
    $linkLocal = @(Get-NetIPAddress -InterfaceIndex $held[0].InterfaceIndex -AddressFamily IPv6 -ErrorAction SilentlyContinue |
        Where-Object { $_.IPAddress -like 'fe80:*' })
    if ($linkLocal.Count -eq 0)
        {
        throw "The interface holding $collectorAddress has no IPv6 link-local address, so the board cannot reach it over IPv6."
        }
    ($linkLocal[0].IPAddress -split '%')[0]
    }

function Build-Image
    {
    if (-not $BoardAddress -or -not $CollectorAddress)
        {
        throw 'A build needs -BoardAddress and -CollectorAddress, the addresses of the board and of this machine on the test network.'
        }
    $builder = $images[$Target].Builder
    $workflow = Get-Content -Raw -LiteralPath (Join-Path $repositoryRoot '.github\workflows\ci.yml')
    if ($workflow -notmatch "ghcr\.io/cososo-ltd/$builder@sha256:[0-9a-f]{64}")
        {
        throw "The $builder image was not found in .github/workflows/ci.yml"
        }
    $builderImage = $Matches[0]
    $addresses = "-DSOLIDSYSLOG_BDD_BOARD_IP=$BoardAddress -DSOLIDSYSLOG_BDD_BOARD_ORACLE=$CollectorAddress"
    if ($Netmask)
        {
        $addresses += " -DSOLIDSYSLOG_BDD_BOARD_NETMASK=$Netmask"
        }
    if ($Gateway)
        {
        $addresses += " -DSOLIDSYSLOG_BDD_BOARD_GATEWAY=$Gateway"
        }
    # A Zephyr build is made from nothing each time, so that one for another
    # network cannot leave its addresses behind.
    $build = if ($preset)
        {
        "cmake --preset $preset $addresses && cmake --build --preset $preset --target $buildTarget"
        }
    else
        {
        "west build -p always -b $zephyrBoard -d $buildDirectory $($images[$Target].Application) -- $addresses $($images[$Target].WestArguments)"
        }
    # Runs as root with every directory trusted, as the CI lane does: the tree
    # belongs to this machine's user, and the build asks git for the commit. A
    # native command's stderr is fatal under 'Stop' when output is redirected,
    # so each is judged by its exit code alone.
    $ErrorActionPreference = 'Continue'
    & docker run --rm --user root `
        -e GIT_CONFIG_COUNT=1 -e GIT_CONFIG_KEY_0=safe.directory -e 'GIT_CONFIG_VALUE_0=*' `
        -v "${repositoryRoot}:$mount" -w $mount $builderImage `
        sh -c $build
    $ErrorActionPreference = 'Stop'
    if ($LASTEXITCODE -ne 0)
        {
        throw "The build of the image failed with exit code $LASTEXITCODE."
        }
    }

if (Get-Process -Name 'otelcol-contrib' -ErrorAction SilentlyContinue)
    {
    throw 'An OpenTelemetry Collector is already running; stop it first, because both would write Bdd/output/received.jsonl.'
    }
# A container's published port is held inside the container host, where a
# probe from here cannot always see it, so Docker is asked directly.
if (Get-Command docker -ErrorAction SilentlyContinue)
    {
    foreach ($protocol in @('udp', 'tcp'))
        {
        # Docker may be installed but not running, in which case nothing of
        # its holds the port; under 'Stop' its stderr would end the run.
        $ErrorActionPreference = 'Continue'
        $holders = @(docker ps --filter "publish=$collectorPort/$protocol" --format '{{.Names}}' 2>$null)
        $ErrorActionPreference = 'Stop'
        if ($holders.Count -gt 0)
            {
            throw "$($protocol.ToUpper()) $collectorPort is published by $($holders -join ', '); stop it for the run: docker stop $($holders -join ' ')"
            }
        }
    }

Push-Location $repositoryRoot
$collector = $null
$exitCode = 1
$environmentBefore = @{}
foreach ($name in $runEnvironment)
    {
    $environmentBefore[$name] = [Environment]::GetEnvironmentVariable($name)
    }
try
    {
    if ($FileStore -and (-not $images[$Target].FileStoreInterval))
        {
        throw "The $Target image has no store on the board, so it has no file-store run."
        }
    if (($SustainedRun -gt 0) -and (-not $images[$Target].SustainedRun))
        {
        throw "The $Target image has no sustained run: the run expects the message the Common target sends."
        }
    if (@(& git status --porcelain --untracked-files=no).Count -gt 0)
        {
        throw 'A tracked file has changes that are not committed, so an image built here is of no commit; commit them first.'
        }
    $programmer = Find-Programmer
    if (-not $SerialPort)
        {
        $SerialPort = Find-SerialPort
        }
    if (-not $SkipBuild)
        {
        Build-Image
        }

    $ErrorActionPreference = 'Continue'
    & $programmer -c port=SWD -w $image -v -rst
    $ErrorActionPreference = 'Stop'
    if ($LASTEXITCODE -ne 0)
        {
        throw "Writing the image to the board failed with exit code $LASTEXITCODE."
        }

    # The steps size their payloads from the target's build-time tunables.
    # Every build's configure overwrites the module they read, so it is
    # regenerated here for this build by the same rule. A Zephyr build has the
    # value in its configuration. Any other has the library's default, unless
    # the build's user tunables file sets the value.
    if ($preset)
        {
        $defaults = Get-Content -Raw -LiteralPath 'Core\Interface\SolidSyslogTunablesDefaults.h'
        if ($defaults -notmatch '#define\s+SOLIDSYSLOG_MAX_MESSAGE_SIZE\s+(\d+)')
            {
            throw 'SOLIDSYSLOG_MAX_MESSAGE_SIZE was not found in SolidSyslogTunablesDefaults.h'
            }
        $maxMessageSize = $Matches[1]
        $cache = Get-Content -Raw -LiteralPath "$buildDirectory/CMakeCache.txt"
        if ($cache -match '(?m)^SOLIDSYSLOG_USER_TUNABLES_FILE:\w+=(\S+)')
            {
            $userTunables = Get-Content -Raw -LiteralPath $Matches[1].Replace("$mount/", '')
            if ($userTunables -match '#define\s+SOLIDSYSLOG_MAX_MESSAGE_SIZE\s+(\d+)')
                {
                $maxMessageSize = $Matches[1]
                }
            }
        }
    else
        {
        $configuration = Get-Content -Raw -LiteralPath "$buildDirectory/zephyr/.config"
        if ($configuration -notmatch '(?m)^CONFIG_SOLIDSYSLOG_MAX_MESSAGE_SIZE=(\d+)')
            {
            throw "CONFIG_SOLIDSYSLOG_MAX_MESSAGE_SIZE was not found in $buildDirectory/zephyr/.config"
            }
        $maxMessageSize = $Matches[1]
        }
    (Get-Content -Raw -LiteralPath 'Bdd\features\steps\solidsyslog_tunables.py.in').Replace('@SOLIDSYSLOG_BDD_MAX_MESSAGE_SIZE@', $maxMessageSize) |
        Set-Content -NoNewline -Encoding utf8 -LiteralPath 'Bdd\features\steps\solidsyslog_tunables.py'

    $env:BDD_TARGET = 'nucleo-f767zi'
    $env:NUCLEO_F767ZI_SERIAL_PORT = $SerialPort
    $env:NUCLEO_F767ZI_BUILD_DIR = $buildDirectory
    $env:NUCLEO_F767ZI_IMAGE = $images[$Target].Banner
    # Empty for an image that sends its address, which removes the variable.
    $env:BDD_TARGET_HOSTNAME = $images[$Target].Hostname
    # Empty leaves the image on the medium it was built to use.
    $env:NUCLEO_F767ZI_STORE_PATH = $StorePath
    $env:STM32_PROGRAMMER_CLI = $programmer
    $env:ORACLE_FORMAT = 'otel-jsonl'
    $env:RECEIVED_LOG = 'Bdd/output/received.jsonl'
    # The UDP and TCP collector config reads its port from the first of these.
    # The one with the TLS listeners has its own ports, and listens on the
    # host the second names.
    $env:VXWORKS64_COLLECTOR_PORT = "$collectorPort"
    $env:OTELCOL_LISTEN_HOST = '0.0.0.0'
    $env:OTELCOL_CONFIG = "Bdd\otel\$($images[$Target].Collector)"
    $env:OTELCOL_TCP_PORTS = if ($images[$Target].Collector -eq 'config.yaml') { "$collectorPort,6514,6515" } else { "$collectorPort" }
    # Empty for an image built for IPv4 alone, which removes each variable:
    # the @ipv6 scenarios run only where the first says the lane has IPv6.
    $env:BDD_ADDRESSING = if ($dualStack) { 'dual-stack' } else { '' }
    $env:OTELCOL_IPV6_LISTEN_HOST = if ($dualStack) { '::' } else { '' }
    $env:NUCLEO_F767ZI_COLLECTOR_IPV6_ADDRESS = if ($dualStack) { Find-CollectorIpv6Address } else { '' }

    New-Item -ItemType Directory -Force -Path 'Bdd\output' | Out-Null
    # A timestamped record of everything that crosses the serial port, and of
    # each reset.
    $env:NUCLEO_F767ZI_CONSOLE_RECORD = Join-Path $repositoryRoot 'Bdd\output\nucleo-f767zi-console.log'
    Remove-Item -LiteralPath $env:NUCLEO_F767ZI_CONSOLE_RECORD -ErrorAction SilentlyContinue
    # Every run starts with no records. The collector rotates a record file at
    # ten megabytes, which one sustained run fills. A sustained run reads the
    # rotated files too, so none may be left from an earlier run. A scenario
    # reads only the newest file, so one left nearly full could be rotated
    # away with the message the scenario is waiting for. Finding none is not
    # an error; one that cannot be removed ends the run.
    Remove-Item -Path 'Bdd\output\received*.jsonl'
    $collector = Start-Process -FilePath 'Bdd\otel\bin\otelcol-contrib.exe' `
        -ArgumentList "--config=$env:OTELCOL_CONFIG" `
        -RedirectStandardOutput 'Bdd\output\otelcol-nucleo-f767zi.out' `
        -RedirectStandardError 'Bdd\output\otelcol-nucleo-f767zi.err' `
        -WindowStyle Hidden -PassThru
    $deadline = (Get-Date).AddSeconds(30)
    $ready = $false
    while (-not $ready)
        {
        if ($collector.HasExited -or ((Get-Date) -gt $deadline))
            {
            $reason = Get-Content -LiteralPath 'Bdd\output\otelcol-nucleo-f767zi.err' -Tail 1 -ErrorAction SilentlyContinue
            throw "The OpenTelemetry Collector did not become ready: $reason"
            }
        try
            {
            $ready = (Invoke-WebRequest -UseBasicParsing -Uri $healthUri -TimeoutSec 1).StatusCode -eq 200
            }
        catch
            {
            Start-Sleep -Milliseconds 250
            }
        }

    # Behave reports progress on stderr too.
    $ErrorActionPreference = 'Continue'
    if ($SustainedRun -gt 0)
        {
        $store = if ($FileStore) { 'file' } else { 'null' }
        $interval = if ($FileStoreInterval) { $FileStoreInterval } else { $images[$Target].FileStoreInterval }
        & python (Join-Path $PSScriptRoot 'Runner\sustained_run.py') $SustainedRun $store $interval
        }
    else
        {
        & python -m behave --tags=$tags @Paths
        }
    $exitCode = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($SustainedRun -le 0)
        {
        Write-Host "Commit under test: $(& git rev-parse HEAD)"
        }
    }
finally
    {
    # Collectors are stopped by name, because an outage scenario replaces the
    # one started above. None was running at the start, so any running now
    # belongs to this run. Stop-Process returns before the process has gone,
    # and a run started straight afterwards would find it and refuse to start,
    # so each is waited for.
    if ($collector)
        {
        $stopped = @(Get-Process -Name 'otelcol-contrib' -ErrorAction SilentlyContinue)
        $stopped | Stop-Process -Force
        $stopped | Wait-Process -Timeout 30 -ErrorAction SilentlyContinue
        }
    foreach ($name in $runEnvironment)
        {
        [Environment]::SetEnvironmentVariable($name, $environmentBefore[$name])
        }
    Pop-Location
    }
exit $exitCode
