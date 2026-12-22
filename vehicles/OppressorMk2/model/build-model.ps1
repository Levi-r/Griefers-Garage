# Builds the custom Oppressor Mk II model from your own copy of the game. Nothing in the game's folder is changed.
# It takes five files out of the game with vicerpf, applies the .patch files next to this script and checks the result.
param(
    [string]$Game,      # folder that holds levels.rpf
    [string]$Vicerpf,   # vicerpf.exe
    [string]$Mods,      # folder that holds ViceHook.dll
    [switch]$Remove     # take the model out again
)
$ErrorActionPreference = 'Stop'
$Files = @(
    @{ New = 'oppr_mk2_a.zdr'; From = '2a81ed5d86bcb999.zdr'; Before = 'D1E68D6DAD6014923C78256AB17F90CCEE1D5962373B25E10514935F338385DF'; After = '9C3DF7D04AB4C2A307CE6C5C59C3C256D6A2F44398E31A56AF76BFC7F3C89020' }
    @{ New = 'oppr_mk2_b.zdr'; From = '2a81ed5d86bcb999.zdr'; Before = 'D1E68D6DAD6014923C78256AB17F90CCEE1D5962373B25E10514935F338385DF'; After = '8480FBF90F86DC2D0F6B9EDE36122A3D10D1317304FE4F9FC509686B8343E7F6' }
    @{ New = 'oppr_mk2_c.zdr'; From = 'd421b43d1fa863a2.zdr'; Before = '3C04E993FB83F7C5DE2360559F0FDB6CAC643C828A793B67066DA5752441280A'; After = 'B6BFFBF10BE28C7B777463EC0ED57A70E12FDEC625FAAA97808BF941D6DC98EF' }
    @{ New = 'oppr_mk2_d.zdr'; From = '61b74ee00f0f597b.zdr'; Before = '145F0F9A9BD48F1637AA903C2CC559A2D8455FB4860219DB4D1B8E13CF157680'; After = 'F6347FDF4D2D95E44CCF3BA3584BE76B4FA07B3A12721B26A9744BA6C86B1C54' }
    @{ New = 'oppr_mk2_e.zdr'; From = 'a39e9307d12530fa.zdr'; Before = '8C34C9E8CFA638B2B01FB577C2C8A3AF7ACA13C01D5C733BFC32EB91BBDF9B64'; After = '3D9B46934F50A3780394AF9272A420E2F57433BE70E674EA5114A164F23EAE67' }
    @{ New = 'am_ld_icons.ztyp'; From = '85e7038fcad99e5d.ztyp'; Before = '1FE9E9633E37B892F576BB4CF2CD6593334FA32DC1DEF01431CED794A69853C4'; After = 'C21D41788E30057CD86E242EB0275FCB26E8FF2CB98C0DF4369AB06B9D28B7B0' }
)
$Folders = @{ '.zdr' = '61d59c3c9e3e2c27.rpf'; '.ztyp' = '022596a2bdf7f0b4.rpf' }

Add-Type -TypeDefinition @'
using System; using System.Diagnostics; using System.IO; using System.IO.Compression; using System.Security.Cryptography; using System.Threading.Tasks;
public static class ModelTool {
    public static byte[] Extract(string exe, string entry) {
        var p = new Process();
        p.StartInfo = new ProcessStartInfo(exe, "cat --loose \"" + entry + "\"") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true };
        p.Start();
        Task<string> err = p.StandardError.ReadToEndAsync();
        var m = new MemoryStream(); p.StandardOutput.BaseStream.CopyTo(m); p.WaitForExit();
        if (p.ExitCode != 0) throw new Exception("vicerpf: " + err.Result.Trim());
        return m.ToArray();
    }
    public static byte[] Apply(byte[] src, string patch) {
        var m = new MemoryStream();
        using (var z = new GZipStream(File.OpenRead(patch), CompressionMode.Decompress)) z.CopyTo(m);
        byte[] b = m.ToArray();
        if (b.Length < 12 || b[0] != 'G' || b[1] != 'G' || b[2] != 'P' || b[3] != '1') throw new Exception("not a patch file: " + patch);
        var o = new byte[BitConverter.ToInt32(b, 4)]; int n = BitConverter.ToInt32(b, 8), at = 0, data = 12 + 8 * n;
        for (int i = 0; i < n; i++) {
            int from = BitConverter.ToInt32(b, 12 + 8 * i), len = BitConverter.ToInt32(b, 16 + 8 * i);
            if (from < 0) { Buffer.BlockCopy(b, data, o, at, len); data += len; } else Buffer.BlockCopy(src, from, o, at, len);
            at += len;
        }
        return o;
    }
    public static string Sha(byte[] b) { using (var s = SHA256.Create()) return BitConverter.ToString(s.ComputeHash(b)).Replace("-", ""); }
}
'@

function Stop-Build($Text) { Write-Host "`n$Text" -ForegroundColor Red; exit 1 }
function Read-Path($Text) { (Read-Host $Text).Trim().Trim('"') }

try {
    # The mods folder: this script lives in mods\OppressorMk2\model
    if (-not $Mods) { $Mods = Split-Path (Split-Path $PSScriptRoot) }
    if (-not (Test-Path -LiteralPath (Join-Path $Mods 'ViceHook.dll'))) {
        Stop-Build "ViceHook.dll isn't in $Mods.`nInstall the mod into your mods folder first, then run this from there."
    }
    $Mods = (Resolve-Path -LiteralPath $Mods).ProviderPath
    $Out = Join-Path $Mods 'loose\OppressorMk2\stream'
    if ($Remove) {
        foreach ($f in $Files) { $p = Join-Path $Out $f.New; if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p } }
        Write-Host 'The custom model is removed. Restart the game to see the plain bike.'
        exit 0
    }

    if (-not $Vicerpf) {
        $Vicerpf = Join-Path $PSScriptRoot 'vicerpf.exe'
        if (-not (Test-Path -LiteralPath $Vicerpf)) {
            $c = Get-Command vicerpf.exe -ErrorAction SilentlyContinue
            $Vicerpf = if ($c) { $c.Source } else { Read-Path 'Drag vicerpf.exe into this window and press Enter' }
        }
    }
    if (Test-Path -LiteralPath $Vicerpf -PathType Container) { $Vicerpf = Join-Path $Vicerpf 'vicerpf.exe' }
    if (-not (Test-Path -LiteralPath $Vicerpf)) { Stop-Build "vicerpf.exe wasn't found: $Vicerpf" }

    if (-not $Game) {   # the model loader's log names the folder once the game has run with it
        $log = Join-Path $Mods 'vicerpf_mods.log'
        if (Test-Path -LiteralPath $log) {
            $hit = Select-String -LiteralPath $log -Pattern '^original executable (.+\.exe): ' | Select-Object -Last 1
            if ($hit) { $Game = Split-Path $hit.Matches[0].Groups[1].Value }
        }
        if (-not $Game -or -not (Test-Path -LiteralPath (Join-Path $Game 'levels.rpf'))) {
            $Game = Read-Path 'Drag the game folder (the one with levels.rpf in it) into this window and press Enter'
        }
    }
    $Levels = Join-Path $Game 'levels.rpf'
    if (-not (Test-Path -LiteralPath $Levels)) { Stop-Build "levels.rpf isn't in $Game" }
    Write-Host "Game: $Game"

    # Everything is built and checked in memory before a single file is written
    $built = @{}
    foreach ($f in $Files) {
        $entry = "$Levels/$($Folders[[IO.Path]::GetExtension($f.From)])/$($f.From)".Replace('\', '/')
        $src = [ModelTool]::Extract($Vicerpf, $entry)
        if ([ModelTool]::Sha($src) -ne $f.Before) {
            Stop-Build "Your game has a different version of a file the model is made from ($($f.From)).`nThis works with game version 1.0.2.1 only. Nothing was changed."
        }
        $new = [ModelTool]::Apply($src, (Join-Path $PSScriptRoot "$($f.New).patch"))
        if ([ModelTool]::Sha($new) -ne $f.After) { Stop-Build "$($f.New) didn't come out right. Download the mod again. Nothing was changed." }
        $built[$f.New] = $new
        Write-Host "  built $($f.New)"
    }
    New-Item -ItemType Directory -Force $Out | Out-Null
    foreach ($n in $built.Keys) { [IO.File]::WriteAllBytes((Join-Path $Out $n), $built[$n]) }

    # Settings from an older version may have the model turned off
    $ini = Join-Path $Mods 'OppressorMk2\OppressorMk2.ini'
    if (Test-Path -LiteralPath $ini) {
        $old = [IO.File]::ReadAllText($ini); $set = $old -replace '(?m)^real_model=0', 'real_model=1'
        if ($set -ne $old) { [IO.File]::WriteAllText($ini, $set) }
    }
    Write-Host "`nDone. The model is in $Out" -ForegroundColor Green

    $loader = Join-Path $Mods 'vicerpf_mods.dll'
    if (-not (Test-Path -LiteralPath $loader)) {
        Write-Host "Still needed: put vicerpf_mods.dll (0.2.5 or newer) in $Mods`nhttps://github.com/0x000NULL/vicerpf-modloader/releases/latest" -ForegroundColor Yellow
    } elseif ((Get-FileHash -LiteralPath $loader).Hash -eq 'E4D6ED852AB97EEF9CEC891F29A19DD342445B5A404B7E5F0015E3FF0D7BD7C5') {
        Write-Host "Your vicerpf_mods.dll is 0.2.4, which can crash the game with this model. Update it first:`nhttps://github.com/0x000NULL/vicerpf-modloader/releases/latest" -ForegroundColor Yellow
    }
    Write-Host 'Restart the game to see it.'
} catch { Stop-Build "$($_.Exception.Message)`nNothing in the game's folder was changed." }
