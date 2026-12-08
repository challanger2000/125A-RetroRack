# Independent native Windows test harness. Does NOT build or modify MDA.
# Supply the exact candidate bundle, an unchanged pinned Tester checkout
# and a new build/evidence directory. No installation or public upload.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Bundle,
    [Parameter(Mandatory=$true)][string]$TesterSource,
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [Parameter(Mandatory=$true)][string]$EvidenceDirectory,
    [switch]$PrivateTestOnly
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$testerPin = '76cc9a941372345580c33de6785bb944184fec32'
$sdkPin = '3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96'
$bundlePath = (Resolve-Path -LiteralPath $Bundle).Path
$sourcePath = (Resolve-Path -LiteralPath $TesterSource).Path
$buildPath = [IO.Path]::GetFullPath($BuildDirectory)
$evidence = [IO.Path]::GetFullPath($EvidenceDirectory)
if (Test-Path -LiteralPath $buildPath) { throw 'Use a new Tester build directory' }
if (Test-Path -LiteralPath $evidence) { throw 'Use a new evidence directory' }
$module = Join-Path $bundlePath 'Contents/x86_64-win/125A MDA RetroRack.vst3'
if (-not (Test-Path -LiteralPath $module -PathType Leaf)) { throw 'Exact MDA module missing' }
$moduleHash = (Get-FileHash -LiteralPath $module -Algorithm SHA256).Hash.ToLowerInvariant()
$actual = (& git -C $sourcePath rev-parse HEAD)
if ($LASTEXITCODE -ne 0 -or $actual -cne $testerPin) { throw 'Tester source pin mismatch' }
$dirty = @(& git -C $sourcePath status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $dirty.Count -ne 0) { throw 'Tester tracked source is not clean' }
& python (Join-Path $PSScriptRoot 'check_independent_report.py') --self-test
if ($LASTEXITCODE -ne 0) { throw 'Independent evidence consistency selftest failed' }
New-Item -ItemType Directory -Path $evidence | Out-Null
& cmake -S $sourcePath -B $buildPath -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE -ne 0) { throw 'Independent tester configure failed' }
$sdk = Join-Path $buildPath '_deps/vst3sdk-src'
$actualSdk = (& git -C $sdk rev-parse HEAD)
if ($LASTEXITCODE -ne 0 -or $actualSdk -cne $sdkPin) { throw 'Validator SDK pin mismatch' }
$targets = @(
    'PluginTester125ADispatcher','PluginTester125ALauncher','PluginTester125AWorker',
    'PluginTester125AReloadProbe','PluginTester125AStateProbe','PluginTester125AEditorLifecycleProbe',
    'PluginTester125AIOEventProbe','PluginTester125AValidatorWrapper','PluginTester125AGuardSelfTest',
    'validator','PluginTester125AQAGoodControl','PluginTester125AQABadNaN'
)
& cmake --build $buildPath --config Release --target @targets --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Independent tester compilation failed' }
function Unique-Item([string]$name,[switch]$Directory) {
    $items = if ($Directory) { @(Get-ChildItem -LiteralPath $buildPath -Recurse -Directory -Filter $name) }
             else { @(Get-ChildItem -LiteralPath $buildPath -Recurse -File -Filter $name) }
    if ($items.Count -ne 1) { throw "Missing or ambiguous $name" }
    return $items[0].FullName
}
$launcher = Unique-Item '125A_Plugin_Tester.exe'
$helper = Unique-Item '125A_Plugin_Tester_GuardSelfTest.exe'
$validator = Unique-Item '125A_Plugin_Tester_SteinbergValidator.exe'
$worker = Unique-Item '125A_Plugin_Tester_Worker.exe'
& $launcher --guard-selftest $helper
if ($LASTEXITCODE -ne 0) { throw 'Guard selftest failed' }
& $worker --qa-realtime-timing-selftest
if ($LASTEXITCODE -ne 0) { throw 'Timing oracle selftest failed' }
& $validator -selftest
if ($LASTEXITCODE -ne 0) { throw 'Validator selftest failed' }
& $validator --qa-summary-selftest
if ($LASTEXITCODE -ne 0) { throw 'Validator evidence oracle failed' }
function Invoke-VerifiedReport([string]$label,[string]$plugin) {
    $folder = Join-Path $evidence $label
    New-Item -ItemType Directory -Path $folder | Out-Null
    $env:125A_PLUGIN_TESTER_REPORT_DIR = $folder
    & $launcher $plugin | Out-Host
    $rc = $LASTEXITCODE
    $json = @(Get-ChildItem -LiteralPath $folder -File -Filter '*_125A_QA_Report.json')
    $qa = @(Get-ChildItem -LiteralPath $folder -File -Filter '*_125A_QA_Report.txt')
    $val = @(Get-ChildItem -LiteralPath $folder -File -Filter '*_125A_Steinberg_Validator.txt')
    $guard = @(Get-ChildItem -LiteralPath $folder -File -Filter '*_125A_QA_Guard_Report.txt')
    foreach ($f in (Get-ChildItem -LiteralPath $folder -File)) {
        Write-Host "----- $label / $($f.Name) -----"
        Get-Content -LiteralPath $f.FullName -Raw | Write-Host
    }
    if ($json.Count -ne 1 -or $qa.Count -ne 1 -or $val.Count -ne 1 -or $guard.Count -ne 0) {
        throw "$label incomplete or guarded evidence (exit $rc)"
    }
    & python (Join-Path $PSScriptRoot 'check_independent_report.py') $json[0].FullName $qa[0].FullName $val[0].FullName $plugin $rc $label | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "$label inconsistent or incomplete evidence" }
    $data = Get-Content -LiteralPath $json[0].FullName -Raw | ConvertFrom-Json
    if ($data.schemaVersion -ne 1 -or $data.pluginPath -cne $plugin -or -not $data.pluginId) {
        throw "$label report identity mismatch"
    }
    $validatorText = Get-Content -LiteralPath $val[0].FullName -Raw
    $summary = [regex]::Matches($validatorText,'Result:\s*(\d+) tests passed,\s*(\d+) tests failed')
    if ($summary.Count -ne 1) { throw "$label missing or ambiguous validator count" }
    return [pscustomobject]@{
        Exit=$rc; Status=$data.status; Passed=[int]$summary[0].Groups[1].Value
        Failed=[int]$summary[0].Groups[2].Value
        Report=(Get-Content -LiteralPath $qa[0].FullName -Raw)
        Data=$data
    }
}
$previousReportDir = $env:125A_PLUGIN_TESTER_REPORT_DIR
try {
    $good = Invoke-VerifiedReport 'positive-control' (Unique-Item '125A_QA_GoodControl.vst3' -Directory)
    if ($good.Exit -ne 0 -or $good.Status -ne 'PASS' -or $good.Passed -le 0 -or $good.Failed -ne 0) {
        throw 'Independent positive control failed'
    }
    $bad = Invoke-VerifiedReport 'negative-control' (Unique-Item '125A_QA_BadNaN.vst3' -Directory)
    if ($bad.Exit -ne 1 -or $bad.Status -ne 'FAIL' -or -not $bad.Report.Contains('[FAIL] Audio Silence process (32-bit)')) {
        throw 'Independent negative control did not detect the intended fault'
    }
    $result = Invoke-VerifiedReport 'MDA' $bundlePath
    $afterHash = (Get-FileHash -LiteralPath $module -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($afterHash -cne $moduleHash) { throw 'Candidate module changed during QA' }
    # Only for a privately sealed DAW test candidate. The original independent
    # status is preserved; no other warning, failure or incomplete report is accepted.
    $expectedWarnings = @(
        '[WARN] Processing setup matrix - 192000 Hz: 0/10 block sizes accepted (rejected: 1 32 64 128 256 512 1024 2048 4096 8192)',
        '[WARN] Processing setup summary - 40/50 sample-rate/buffer-size combinations accepted',
        '[WARN] Actual processing matrix (32-bit) - 15 profiles processed (3 blocks each), 5 rejected by setup, 0 failed during processing; same component instance'
    )
    $findings = @($result.Data.findings)
    $warnings = @($findings | Where-Object { $_.StartsWith('[WARN]') })
    $fails = @($findings | Where-Object { $_.StartsWith('[FAIL]') })
    $passes = @($findings | Where-Object { $_.StartsWith('[PASS]') })
    $sameWarnings = $false
    if ($warnings.Count -eq 3) {
        $diff = @(Compare-Object -ReferenceObject $expectedWarnings -DifferenceObject $warnings -CaseSensitive)
        $sameWarnings = ($diff.Count -eq 0)
    }
    $rateWarningOnly = ($result.Status -ceq 'WARNING' -and $result.Exit -eq 0 -and
        $result.Data.testerVersion -ceq '0.3.3' -and $result.Data.exitCode -eq 0 -and
        $result.Data.counts.warning -eq 3 -and $result.Data.counts.fail -eq 0 -and
        $result.Data.counts.pass -eq $passes.Count -and $passes.Count -gt 0 -and
        $warnings.Count -eq 3 -and $fails.Count -eq 0 -and $sameWarnings -and
        $result.Passed -eq 47 -and $result.Failed -eq 0)
    $privateCandidate = [bool]($PrivateTestOnly -and $rateWarningOnly)
    $manifest = @{
        module_sha256=$moduleHash; tester_commit=$testerPin; sdk_commit=$sdkPin
        tester_status=$result.Status; tester_exit=$result.Exit
        validator_passed=$result.Passed; validator_failed=$result.Failed
        positive_control='PASS'; negative_control='PASS'
        daW_ASIO='NOT_RUN'; private_test_only=$privateCandidate
        release_approved=$false
    }
    $manifest | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence 'INDEPENDENT-QA.json') -Encoding utf8
    Write-Host "MDA_INDEPENDENT_QA module=$moduleHash tester=$($result.Status) validator=$($result.Passed)/$($result.Failed)"
    # A private candidate can be sealed, but the workflow subsequently fails
    # its strict independent gate. Raw WARNING is never promoted to PASS.
    if ($privateCandidate) { Write-Host 'PRIVATE_DAW_TEST_ONLY: known unsupported 192k warnings'; exit 0 }
    if ($result.Exit -ne 0 -or $result.Status -ne 'PASS' -or $result.Passed -le 0 -or $result.Failed -ne 0) { exit 1 }
} finally {
    $env:125A_PLUGIN_TESTER_REPORT_DIR = $previousReportDir
}
