# PwshClink PowerShell host: executes length-prefixed UTF-8 commands from stdin.
# Protocol: [4-byte little-endian length][UTF-8 PowerShell code]
# Responses are UTF-8 lines; control lines start with 0x1e (record separator).
$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
$RS = [char]0x1e
$utf8 = New-Object System.Text.UTF8Encoding($false)
$stdin = [Console]::OpenStandardInput()
$stdout = [Console]::OpenStandardOutput()

function PwshClink-Write([string]$text) {
    $bytes = $utf8.GetBytes($text + "`n")
    $stdout.Write($bytes, 0, $bytes.Length)
    $stdout.Flush()
}

function PwshClink-ReadExactly([int]$count) {
    $buf = New-Object byte[] $count
    $off = 0
    while ($off -lt $count) {
        $n = $stdin.Read($buf, $off, $count - $off)
        if ($n -le 0) { return $null }
        $off += $n
    }
    return $buf
}

PwshClink-Write ($RS + 'PWSHCLINK:READY')

while ($true) {
    $lenBytes = PwshClink-ReadExactly 4
    if ($null -eq $lenBytes) { break }
    $len = [BitConverter]::ToInt32($lenBytes, 0)
    if ($len -lt 0 -or $len -gt 52428800) { break }
    $data = PwshClink-ReadExactly $len
    if ($null -eq $data) { break }
    $code = $utf8.GetString($data)

    if ($code -eq '__PWSHCLINK_EXIT__') { break }

    if ($code -eq '__PWSHCLINK_COMMANDS__') {
        $names = Get-Command -CommandType Alias,Function,Cmdlet,Application -ErrorAction SilentlyContinue |
            ForEach-Object { $_.Name } | Sort-Object -Unique
        foreach ($name in $names) { PwshClink-Write ([string]$name) }
        PwshClink-Write ($RS + 'PWSHCLINK:PWD' + [char]9 + (Get-Location).Path)
        PwshClink-Write ($RS + 'PWSHCLINK:DONE')
        continue
    }

    try {
        $text = . { Invoke-Expression $code } 6>&1 2>&1 | Out-String -Width 200
        if ($text) { $text = $text.TrimEnd()
            foreach ($line in ($text -split "`r?`n")) { PwshClink-Write ([string]$line) }
        }
    } catch {
        PwshClink-Write ('ERROR: ' + $_.Exception.Message)
    }
    PwshClink-Write ($RS + 'PWSHCLINK:PWD' + [char]9 + (Get-Location).Path)
    PwshClink-Write ($RS + 'PWSHCLINK:DONE')
}

