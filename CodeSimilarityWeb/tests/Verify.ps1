param([Parameter(Mandatory = $true)][string]$Analyzer)

$ErrorActionPreference = 'Stop'
$Analyzer = (Resolve-Path -LiteralPath $Analyzer).Path
$samples = Join-Path (Split-Path $PSScriptRoot) 'samples'
$work = Join-Path ([System.IO.Path]::GetTempPath()) ('similarity-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null

function Compare-Source($first, $second) {
    $report = (& $Analyzer $first $second) -join "`n"
    if ($LASTEXITCODE -ne 0) { throw 'Comparison failed.' }
    return $report
}

function Read-Metric($report, $label) {
    $match = [regex]::Match($report, '(?m)^\s*' + [regex]::Escape($label) + '\s*=\s*([0-9.]+)')
    if (!$match.Success) { throw "Missing metric: $label" }
    return [double]::Parse($match.Groups[1].Value, [cultureinfo]::InvariantCulture)
}

function Assert-Count($report, $name, $first, $second) {
    if ($report -notmatch "(?m)^$name +$first +$second +\d+ *$") {
        throw "Unexpected frequencies for $name; expected $first and $second."
    }
}

Push-Location $work
try {
    $programs = Get-ChildItem -LiteralPath $samples -Filter '*.cpp' | Sort-Object Name
    foreach ($program in $programs) {
        $exe = Join-Path $work ($program.BaseName + '.exe')
        & cl.exe /nologo /std:c++20 /EHsc /W4 /WX $program.FullName "/Fe:$exe"
        if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $($program.Name)" }
        $output = (& $exe) -join "`n"
        if ($LASTEXITCODE -ne 0) { throw "Execution failed: $($program.Name)" }
        $expected = switch -Wildcard ($program.Name) {
            '*sort*' { '11 12 22 25 64' }
            '*linked_list*' { '10 -> 30 -> NULL' }
            '*matrix*' { "43`t50" }
        }
        if (!$output.Contains($expected)) { throw "Unexpected output: $($program.Name)" }
    }

    $keyword = 's_kw (Euclidean, assignment)'
    $combined = 's_comb (weighted)'
    $same = Compare-Source $programs[0].FullName $programs[0].FullName
    $renamed = Compare-Source $programs[0].FullName $programs[1].FullName
    $linked = Compare-Source $programs[0].FullName $programs[2].FullName
    $matrix = Compare-Source $programs[0].FullName $programs[3].FullName
    if ((Read-Metric $same $combined) -ne 0 -or (Read-Metric $renamed $keyword) -ne 0) {
        throw 'Same file or renamed sort should have matching frequencies.'
    }
    Assert-Count $renamed 'size' 0 9
    $renamedDistance = Read-Metric $renamed $combined
    if ($renamedDistance -le 0) { throw 'Renaming should affect the combined score.' }
    foreach ($different in @($linked, $matrix)) {
        if ((Read-Metric $different $keyword) -le 0 -or
            (Read-Metric $different $combined) -le $renamedDistance) {
            throw 'The different programs should be farther away than the renamed sort.'
        }
    }

    $fixture = Join-Path $work 'token counts.cpp'
    $empty = Join-Path $work 'empty.cpp'
    $baseline = Join-Path $work 'baseline.cpp'
    $source = @'
  /* ignored */ #define NOISE void \
  while
// if \
else
int main() {
    int size = 1+sizeof(1'000);
    auto wide = L"class";
    auto raw = u8R"tag(" break {)tag";
    ret\
urn size;
}
'@
    $source = $source -replace '\r?\n', "`r`n"
    [IO.File]::WriteAllText($fixture, $source, [Text.UTF8Encoding]::new($true))
    [IO.File]::WriteAllText($baseline, 'int main() { return 0; }')
    [IO.File]::WriteAllText($empty, '')
    $tokens = Compare-Source $fixture $baseline
    Assert-Count $tokens 'int' 2 1
    Assert-Count $tokens 'return' 1 1
    Assert-Count $tokens 'sizeof' 1 0
    Assert-Count $tokens 'auto' 2 0
    Assert-Count $tokens 'size' 2 0
    foreach ($ignored in @('void', 'while', 'if', 'else', 'class', 'break')) {
        Assert-Count $tokens $ignored 0 0
    }
    $keywordSection = ($tokens -split '(?m)^\[2\]', 2)[0]
    $rows = [regex]::Matches($keywordSection, '(?m)^\w+ +(\d+) +(\d+) +\d+ *$')
    foreach ($column in 1, 2) {
        $expectedVector = ($rows | ForEach-Object { $_.Groups[$column].Value }) -join ', '
        if (!$tokens.Contains("X$column = [$expectedVector]")) {
            throw "X$column does not match the ordered keyword table."
        }
    }
    if ((Read-Metric $tokens $keyword) -ne 2.4495) { throw 'Expected sqrt(6).' }
    $noEvidence = Compare-Source $empty $empty
    if ((Read-Metric $noEvidence $combined) -ne 0 -or $noEvidence -notmatch 'NO KEYWORD OR IDENTIFIER EVIDENCE') {
        throw 'Empty files must compare without claiming a match.'
    }

    $demo = (& $Analyzer --demo) -join "`n"
    if ($LASTEXITCODE -ne 0 -or [regex]::Matches($demo, '(?m)^### ').Count -ne 6) {
        throw 'Demo should compare all six pairs from outside the checkout.'
    }
    cmd.exe /d /c "`"`"$Analyzer`" missing.cpp empty.cpp >NUL 2>NUL`""
    if ($LASTEXITCODE -ne 1) { throw 'Missing input should return exit code 1.' }
    Write-Output 'All similarity checks passed.'
} finally {
    Pop-Location
    Get-ChildItem -LiteralPath $work -File | Remove-Item
    Remove-Item -LiteralPath $work
}
