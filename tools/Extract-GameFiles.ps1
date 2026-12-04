<#
  Extract-GameFiles.ps1 - copies only the files you ask for out of Starfield's BA2 archives, into
  one folder, keeping their folder paths. Nothing else is unpacked.

  Default: every planet colour map (textures\planets\houdiniplanets\biomemasks\*_color.dds) from
  the game's own "Starfield - *.ba2" archives into F:\Ad Astra\Extracted Vanilla.

  Run it by double-clicking "Extract-GameFiles.bat" next to it, or from PowerShell:
    powershell -ExecutionPolicy Bypass -File Extract-GameFiles.ps1
    powershell -ExecutionPolicy Bypass -File Extract-GameFiles.ps1 -Filter "textures/planets/houdiniplanets/*" -Out "D:\SF files"
  -Filter takes one or more patterns (* matches anything, / or \ between folders, any case).
  -List only lists what would be extracted.

  Reads the archive formats Starfield uses: general (GNRL) and texture (DX10) archives, versions 1-3,
  zlib or LZ4 compressed. Textures are written as .dds with a DX10 header (the archive keeps only
  the format number, size and mips). Planets, not Balls tools; not affiliated with Bethesda.
#>
[CmdletBinding(PositionalBinding = $false)]
param(
	[string]   $GameData = "F:\SteamLibrary\steamapps\common\Starfield\Data",
	[string]   $Out      = "F:\Ad Astra\Extracted Vanilla",
	[string[]] $Filter   = @("textures/planets/houdiniplanets/biomemasks/*_color.dds"),
	[string]   $Archives = "Starfield - *.ba2",
	[switch]   $List,
	# "powershell -File" can't pass a list: "-Filter a, b" arrives as "a," and a stray "b". Take
	# the stray patterns too, and split on commas, so both spellings work.
	[Parameter(ValueFromRemainingArguments = $true)] [string[]] $MoreFilters
)
$Filter = @(@($Filter) + @($MoreFilters) | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })

$code = @'
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;

public static class PnbBa2
{
	static Regex ToRegex(string[] patterns)
	{
		var parts = new List<string>();
		foreach (var p in patterns) {
			var norm = p.Replace('\\', '/');
			parts.Add("^" + Regex.Escape(norm).Replace("\\*", ".*").Replace("\\?", ".") + "$");
		}
		return new Regex(string.Join("|", parts.ToArray()), RegexOptions.IgnoreCase);
	}

	static void Lz4Block(byte[] src, byte[] dst)
	{
		int s = 0, d = 0;
		while (s < src.Length) {
			int token = src[s++];
			int lit = token >> 4;
			if (lit == 15) { int b; do { b = src[s++]; lit += b; } while (b == 255); }
			Buffer.BlockCopy(src, s, dst, d, lit);
			s += lit; d += lit;
			if (s >= src.Length) break;
			int off = src[s] | (src[s + 1] << 8);
			s += 2;
			int ml = token & 15;
			if (ml == 15) { int b; do { b = src[s++]; ml += b; } while (b == 255); }
			ml += 4;
			int m = d - off;
			for (int i = 0; i < ml; i++) dst[d++] = dst[m++];
		}
	}

	static byte[] Unpack(FileStream fs, long offset, uint packed, uint size, uint comp)
	{
		fs.Seek(offset, SeekOrigin.Begin);
		var raw = new byte[packed == 0 ? size : packed];
		int got = 0;
		while (got < raw.Length) { int n = fs.Read(raw, got, raw.Length - got); if (n <= 0) throw new IOException("archive ends early"); got += n; }
		if (packed == 0) return raw;
		var outBuf = new byte[size];
		if (comp == 3) { Lz4Block(raw, outBuf); return outBuf; }
		// zlib: skip its 2-byte header, then raw deflate
		using (var ms = new MemoryStream(raw, 2, raw.Length - 2))
		using (var ds = new DeflateStream(ms, CompressionMode.Decompress)) {
			int at = 0;
			while (at < outBuf.Length) { int n = ds.Read(outBuf, at, outBuf.Length - at); if (n <= 0) break; at += n; }
		}
		return outBuf;
	}

	static int BlockBytes(int f)
	{
		if ((f >= 70 && f <= 72) || (f >= 79 && f <= 81)) return 8;     // BC1, BC4
		if ((f >= 73 && f <= 78) || (f >= 82 && f <= 84) || (f >= 94 && f <= 99)) return 16;  // BC2, BC3, BC5, BC6H, BC7
		return 0;
	}

	static int BytesPerPixel(int f)
	{
		switch (f) {
			case 2: return 16;                              // R32G32B32A32_FLOAT
			case 10: case 11: return 8;                     // R16G16B16A16
			case 24: case 26: case 27: case 28: case 29: case 87: case 88: case 91: return 4;
			case 49: case 50: case 54: case 56: case 57: return 2;
			case 61: case 62: case 65: return 1;
			default: return 4;
		}
	}

	static byte[] DdsHeader(int width, int height, int mips, int format, bool cube)
	{
		var ms = new MemoryStream();
		var w = new BinaryWriter(ms);
		int bb = BlockBytes(format);
		int linear = bb > 0 ? Math.Max(1, (width + 3) / 4) * Math.Max(1, (height + 3) / 4) * bb : width * height * BytesPerPixel(format);
		w.Write(Encoding.ASCII.GetBytes("DDS "));
		w.Write(124);
		w.Write(0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000);
		w.Write(height); w.Write(width); w.Write(linear); w.Write(0); w.Write(Math.Max(1, mips));
		for (int i = 0; i < 11; i++) w.Write(0);
		w.Write(32); w.Write(0x4); w.Write(Encoding.ASCII.GetBytes("DX10")); for (int i = 0; i < 5; i++) w.Write(0);
		w.Write(0x1000 | 0x8 | 0x400000); w.Write(cube ? 0xFE00 : 0); w.Write(0); w.Write(0); w.Write(0);
		w.Write(format); w.Write(3); w.Write(cube ? 4 : 0); w.Write(1); w.Write(0);
		w.Flush();
		return ms.ToArray();
	}

	public static int Extract(string archive, string[] patterns, string outDir, bool listOnly, List<string> log)
	{
		var re = ToRegex(patterns);
		int written = 0;
		using (var fs = new FileStream(archive, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20)) {
			var r = new BinaryReader(fs);
			if (Encoding.ASCII.GetString(r.ReadBytes(4)) != "BTDX") { log.Add("  not a BA2 archive"); return 0; }
			uint version = r.ReadUInt32();
			string type = Encoding.ASCII.GetString(r.ReadBytes(4));
			uint count = r.ReadUInt32();
			long nameTable = (long)r.ReadUInt64();
			if (version >= 2) r.ReadUInt64();
			uint comp = version == 3 ? r.ReadUInt32() : 0;
			long records = fs.Position;

			var names = new string[count];
			fs.Seek(nameTable, SeekOrigin.Begin);
			for (int i = 0; i < count; i++) { int len = r.ReadUInt16(); names[i] = Encoding.ASCII.GetString(r.ReadBytes(len)).Replace('\\', '/'); }
			fs.Seek(records, SeekOrigin.Begin);

			for (int i = 0; i < count; i++) {
				if (type == "GNRL") {
					r.ReadBytes(16);  // name hash, extension, directory hash, flags
					long offset = (long)r.ReadUInt64();
					uint packed = r.ReadUInt32(), size = r.ReadUInt32();
					r.ReadUInt32();
					if (!re.IsMatch(names[i])) continue;
					long back = fs.Position;
					if (listOnly) { log.Add("  " + names[i]); written++; continue; }
					var data = Unpack(fs, offset, packed, size, comp);
					var path = Path.Combine(outDir, names[i].Replace('/', '\\'));
					Directory.CreateDirectory(Path.GetDirectoryName(path));
					File.WriteAllBytes(path, data);
					written++;
					fs.Seek(back, SeekOrigin.Begin);
				} else if (type == "DX10") {
					r.ReadBytes(12);  // name hash, extension, directory hash
					r.ReadByte();
					int chunks = r.ReadByte();
					int chunkHeader = r.ReadUInt16();
					int height = r.ReadUInt16(), width = r.ReadUInt16();
					int mips = r.ReadByte(), format = r.ReadByte(), flags = r.ReadByte();
					r.ReadByte();  // tile mode
					var offs = new long[chunks]; var packs = new uint[chunks]; var sizes = new uint[chunks];
					for (int c = 0; c < chunks; c++) {
						offs[c] = (long)r.ReadUInt64(); packs[c] = r.ReadUInt32(); sizes[c] = r.ReadUInt32();
						r.ReadUInt16(); r.ReadUInt16(); r.ReadUInt32();
						if (chunkHeader > 24) r.ReadBytes(chunkHeader - 24);
					}
					if (!re.IsMatch(names[i])) continue;
					if (listOnly) { log.Add(string.Format("  {0} ({1}x{2}, format {3})", names[i], width, height, format)); written++; continue; }
					long back = fs.Position;
					var path = Path.Combine(outDir, names[i].Replace('/', '\\'));
					Directory.CreateDirectory(Path.GetDirectoryName(path));
					using (var o = new FileStream(path, FileMode.Create, FileAccess.Write)) {
						var head = DdsHeader(width, height, mips, format, (flags & 1) != 0);
						o.Write(head, 0, head.Length);
						for (int c = 0; c < chunks; c++) { var data = Unpack(fs, offs[c], packs[c], sizes[c], comp); o.Write(data, 0, data.Length); }
					}
					written++;
					fs.Seek(back, SeekOrigin.Begin);
				} else {
					log.Add("  archive type " + type + " isn't one this script reads");
					return written;
				}
			}
		}
		return written;
	}
}
'@

try { Add-Type -TypeDefinition $code -Language CSharp } catch { Write-Host "Couldn't build the extractor: $_" -ForegroundColor Red; exit 1 }

if (-not (Test-Path $GameData)) { Write-Host "Game Data folder not found: $GameData (use -GameData)" -ForegroundColor Red; exit 1 }
$files = Get-ChildItem -Path $GameData -Filter $Archives | Sort-Object Name
if (-not $files) { Write-Host "No archives matching '$Archives' in $GameData" -ForegroundColor Red; exit 1 }
if (-not $List) { New-Item -ItemType Directory -Force -Path $Out | Out-Null }

Write-Host ("Looking for: " + ($Filter -join ", "))
Write-Host ("In {0} archive(s) in {1}" -f $files.Count, $GameData)
if (-not $List) { Write-Host "Into: $Out" }
$total = 0
foreach ($f in $files) {
	$log = New-Object 'System.Collections.Generic.List[string]'
	try {
		$n = [PnbBa2]::Extract($f.FullName, $Filter, $Out, [bool]$List, $log)
	} catch {
		Write-Host ("{0}: failed - {1}" -f $f.Name, $_.Exception.Message) -ForegroundColor Red
		continue
	}
	if ($n -gt 0 -or $log.Count -gt 0) { Write-Host ("{0}: {1} file(s)" -f $f.Name, $n) }
	foreach ($line in $log) { Write-Host $line }
	$total += $n
}
Write-Host ("Done: {0} file(s){1}." -f $total, $(if ($List) { " found" } else { " written to $Out" })) -ForegroundColor Green
