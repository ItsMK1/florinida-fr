using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

[assembly: AssemblyTitle("Florinida FR Setup")]
[assembly: AssemblyProduct("Florinida FR")]

internal static class Setup
{
    static readonly System.Version BuildVersion = typeof(Setup).Assembly.GetName().Version;
    internal static readonly string Version = BuildVersion.ToString(BuildVersion.Revision > 0 ? 4 : 3);
    internal const string Plugin = "Florinida FR.dll", Renderer = "FlorinidaHud.renderer";
    static readonly string[] InstallFiles = { Plugin, Renderer, "Florinida FR.ini", "Florinida FR-station.ini",
        "Florinida FR-streets.ini", "Install-FlorinidaFR.ps1", "Install-patrol-runtime.ps1" };
    static readonly string Preference = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Florinida FR", "larp-folder.txt");

    // Optional VIbrant FR companion: only in the full release ZIP, extracted beside the scripts when present.
    internal const string Companion = "VIbrantFR.asi";
    internal static Stream Payload() { return typeof(Setup).Assembly.GetManifestResourceStream("release.zip"); }
    internal static readonly bool HasCompanion = CompanionShipped();
    // Leonida Voices, FFR edition: an optional extra, copied only when the player ticks it.
    static readonly string[] VoiceFiles = {"LeonidaVoices.asi","LeonidaVoices.ini","anims.tsv","scenarios.tsv","districts.tsv","SOURCE.txt","LICENSE","THIRD-PARTY.md","LICENSES.txt","FFR-CHANGES.md"};
    internal static readonly bool HasVoices = Shipped("voices/LeonidaVoices.asi");
    internal static bool VoicesInstalled(string root)
    {
        return Valid(root) && File.Exists(Path.Combine(root,"mods","LeonidaVoices","FFR-CHANGES.md"));
    }
    static bool Shipped(string entry) { using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read)) return zip.GetEntry(entry) != null; }
    // The mod's language: what it shows on screen and what the voices speak. Same codes as language.hpp.
    internal static readonly string[] LanguageCodes = {"en","fr","es","de","pt","ar"};
    internal static readonly string[] LanguageNames = {"English","Fran\u00e7ais","Espa\u00f1ol","Deutsch","Portugu\u00eas","\u0627\u0644\u0639\u0631\u0628\u064a\u0629"};
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern uint GetPrivateProfileString(string section,string key,string otherwise,StringBuilder text,uint size,string file);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool WritePrivateProfileString(string section,string key,string value,string file);
    static string SettingsFile(string root) { return Path.Combine(Path.GetFullPath(root),"mods","Florinida FR.ini"); }
    // The installed choice, or the Windows language on a first install.
    internal static int CurrentLanguage(string root)
    {
        int windows=Math.Max(0,Array.IndexOf(LanguageCodes,System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName));
        if(!Installed(root) || !File.Exists(SettingsFile(root))) return windows;
        var code=new StringBuilder(16);
        GetPrivateProfileString("General","Language","en",code,16,SettingsFile(root));
        return Math.Max(0,Array.IndexOf(LanguageCodes,code.ToString().ToLowerInvariant()));
    }
    internal static void SetLanguage(string root,string code)
    {
        if(!LanguageCodes.Contains(code)) throw new ArgumentException("Unknown language. Use "+string.Join(", ",LanguageCodes)+".");
        if(Installed(root) && File.Exists(SettingsFile(root)) && LanguageCodes[CurrentLanguage(root)]==code) return; // also when the file is read-only
        if(!WritePrivateProfileString("General","Language",code,SettingsFile(root))) throw new IOException("The language could not be saved. Choose it in the radio instead.");
    }
    // Setup's own texts: English in the code, looked up only when shown, so reports and checks never change with the language.
    static readonly Dictionary<string,string> texts=new Dictionary<string,string>();
    internal static void ShowIn(int language)
    {
        texts.Clear();
        if(language==0) return;
        using(var source=new StreamReader(typeof(Setup).Assembly.GetManifestResourceStream(LanguageCodes[language]+".txt"),Encoding.UTF8)) {
            string line;
            while((line=source.ReadLine())!=null) { int tab=line.IndexOf('\t'); if(tab>0) texts[line.Substring(0,tab)]=line.Substring(tab+1); }
        }
    }
    internal static string T(string english) { string found; return texts.TryGetValue(english,out found) ? found : english; }
    static bool CompanionShipped()
    {
        using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read)) return zip.GetEntry(Companion) != null;
    }
    internal static string ReleaseNotes()
    {
        using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read))
        using (var source = new StreamReader(zip.GetEntry("RELEASE-NOTES.md").Open(), Encoding.UTF8))
            return source.ReadToEnd();
    }
    internal static Image Artwork(string file)
    {
        using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read))
        using (var source = zip.GetEntry("assets/branding/florinida-fr-" + file + ".png").Open())
        using (var image = Image.FromStream(source)) return new Bitmap(image);
    }
    internal const string ChooseLauncher = "Choose the folder of your runner: LARP, LARP Frontier, VODKA, Vodka Continued, Suspect, Darner, VIctory Bogdy, Mandy, Clancy or Tequila.";
    static bool Frontier(string root)
    {
        // A Frontier installation may also include both regular Series scripts.
        // The shortcut hub alone is not a game installation.
        return File.Exists(Path.Combine(root, "launcher.cmd")) &&
            new[]{"larp.exe","launch.ps1","launcher.ps1","tracks.ps1"}.All(f => File.Exists(Path.Combine(root,"bin",f)));
    }
    static string Local(string name) { return Path.Combine(Environment.GetEnvironmentVariable("LOCALAPPDATA") ?? "", name); }
    // Suspect reads mods from its data folder, never from beside its launcher. home.txt names the folder if it was moved.
    static List<string> SuspectData()
    {
        var data = new List<string>{ Local("Suspect"), Local("VIctorySuspect") };
        try {
            string moved = Path.Combine(data[0], "home.txt");
            if (File.Exists(moved)) data.Add((File.ReadLines(moved).FirstOrDefault() ?? "").Trim());
        } catch (IOException) { } catch (UnauthorizedAccessException) { }
        return data.Where(p => Regex.IsMatch(p, @"^[a-zA-Z]:[\\/]")).Select(p => p.TrimEnd('\\','/')).ToList();
    }
    // Same rules as Get-FlorinidaLauncher in Install-patrol-runtime.ps1.
    static readonly string[,] Runners = {
        {"larp_runtime.dll","LARP"},{"darner.exe","Darner"},{"victory-amd.exe","VIctory Bogdy"},{"victory-nvidia.exe","VIctory Bogdy"},
        {@"native\victory-amd.exe","VIctory Bogdy"},{@"native\victory-nvidia.exe","VIctory Bogdy"},{"leonida.exe","Mandy"},{@"bin\clancy.exe","Clancy"},{"tequila.exe","Tequila"} };
    internal static string Launcher(string root)
    {
        if (!Directory.Exists(root)) return null;
        if (new[]{"vodka.exe","vodka-continued.exe"}.Any(f => File.Exists(Path.Combine(root, f)))) return "VODKA";
        if (Frontier(root)) return "LARP Frontier";
        if (File.Exists(Path.Combine(root, "series-x.cmd")) || File.Exists(Path.Combine(root, "series-s.cmd"))) return "LARP";
        string folder = Path.GetFullPath(root).TrimEnd('\\','/');
        if (SuspectData().Contains(folder, StringComparer.OrdinalIgnoreCase)) return "Suspect";
        // The inner native folder holds a second copy of the program. Mods go beside the outer one.
        if (Path.GetFileName(folder).Equals("native", StringComparison.OrdinalIgnoreCase)) return null;
        for (int i = 0; i < Runners.GetLength(0); ++i) if (File.Exists(Path.Combine(root, Runners[i,0]))) return Runners[i,1];
        return null;
    }
    internal static bool Valid(string root) { return Launcher(root) != null; }
    internal static bool Installed(string root)
    {
        return Valid(root) && new[]{Plugin,Renderer}.Any(f => File.Exists(Path.Combine(root, "mods", f)));
    }
    internal static void Remember(string path)
    {
        try { Directory.CreateDirectory(Path.GetDirectoryName(Preference)); File.WriteAllText(Preference, path); }
        catch (IOException) { } catch (UnauthorizedAccessException) { }
    }
    internal static List<string> Discover(string near)
    {
        var found = new List<string>();
        Action<string> add = p => {
            if (Valid(p)) {
                string normalized = new DirectoryInfo(p).FullName;
                if (normalized.Length > Path.GetPathRoot(normalized).Length) normalized = normalized.TrimEnd('\\','/');
                if (!found.Contains(normalized, StringComparer.OrdinalIgnoreCase)) found.Add(normalized);
            }
        };
        try { if (File.Exists(Preference)) add(File.ReadAllText(Preference).Trim()); }
        catch (IOException) { } catch (UnauthorizedAccessException) { }
        // Frontier records the active track outside the launcher folder.
        try {
            var pointer = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "larp-frontier", "install.txt");
            if (File.Exists(pointer)) {
                string active = (File.ReadLines(pointer).FirstOrDefault() ?? "").Trim();
                if (Regex.IsMatch(active, @"^[a-zA-Z]:[\\/]") && Frontier(active)) add(active);
            }
        } catch (IOException) { } catch (UnauthorizedAccessException) { } catch (ArgumentException) { }
        foreach (var folder in SuspectData()) add(folder);
        try { foreach (var version in Directory.EnumerateDirectories(Local(@"VIctoryBogdy\launcher\versions"))) add(version); }
        catch (IOException) { } catch (UnauthorizedAccessException) { }
        foreach (var name in new[]{"larp","larp-znver5","larp-bench","larp-diag","vodka","vodka-continued","vodka-launcher",
            "darner","victory-amd","victory-nvidia","leonida","mandy-launcher","clancy","tequila","tequila-launcher"})
        foreach (var process in Process.GetProcessesByName(name))
        using (process) {
            try {
                var bin = new FileInfo(process.MainModule.FileName).Directory;
                add(bin.FullName); if (bin.Parent != null) add(bin.Parent.FullName);
            } catch (System.ComponentModel.Win32Exception) { } catch (InvalidOperationException) { }
        }
        var roots = new List<string>{ near, Environment.CurrentDirectory, AppDomain.CurrentDomain.BaseDirectory,
            Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Downloads") };
        foreach (var drive in DriveInfo.GetDrives().Where(d => d.DriveType == DriveType.Fixed)) {
            roots.Add(Path.Combine(drive.Name, "Games")); roots.Add(Path.Combine(drive.Name, "Solo Games"));
        }
        foreach (var root in roots.Where(Directory.Exists).Distinct(StringComparer.OrdinalIgnoreCase)) {
            var dir = new DirectoryInfo(root);
            for (int level = 0; dir != null && level < 4; ++level, dir = dir.Parent) add(dir.FullName);
            try { foreach (var child in Directory.EnumerateDirectories(root)) add(child); }
            catch (IOException) { } catch (UnauthorizedAccessException) { }
        }
        return found;
    }
    static string Quote(string path) { return "\"" + path + "\""; }
    internal static string Change(string operation, string folder, string runtime, bool repairViceHook=false, bool? voices=null)
    {
        if (!Valid(folder)) throw new IOException(ChooseLauncher);
        if (!new[]{"Install","Update","Uninstall"}.Contains(operation)) throw new ArgumentException("Unknown operation.");
        string root = Path.GetFullPath(folder);
        if (root.Length > Path.GetPathRoot(root).Length) root = root.TrimEnd('\\','/');
        string temp = Path.Combine(Path.GetTempPath(), "FlorinidaFR-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(temp);
        try {
            using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read)) {
                foreach (var name in InstallFiles)
                    zip.GetEntry(name).ExtractToFile(Path.Combine(temp, name));
                var companion = zip.GetEntry(Companion);
                if (companion != null) companion.ExtractToFile(Path.Combine(temp, Companion));
                if (HasVoices) {
                    Directory.CreateDirectory(Path.Combine(temp,"voices"));
                    foreach (var name in VoiceFiles) zip.GetEntry("voices/"+name).ExtractToFile(Path.Combine(temp,"voices",name));
                }
            }
            var info = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, @"WindowsPowerShell\v1.0\powershell.exe"));
            info.UseShellExecute = false; info.CreateNoWindow = true;
            info.RedirectStandardOutput = info.RedirectStandardError = true;
            // Use an environment value for the chosen path so punctuation is always literal.
            info.EnvironmentVariables["FR_SETUP_ROOT"] = root;
            info.EnvironmentVariables["FR_SETUP_RUNTIME"] = runtime ?? "";
            info.EnvironmentVariables["PSModulePath"] = Path.Combine(Environment.SystemDirectory, @"WindowsPowerShell\v1.0\Modules");
            info.WorkingDirectory = temp;
            info.Arguments = "-NoProfile -NonInteractive -ExecutionPolicy Bypass -Command " +
                Quote("$ErrorActionPreference='Stop'; try { & './Install-FlorinidaFR.ps1' -LauncherFolder $env:FR_SETUP_ROOT " +
                "-RuntimeFile $env:FR_SETUP_RUNTIME -Operation " + operation + (repairViceHook ? " -RepairViceHook" : "") +
                (voices.HasValue && operation != "Uninstall" ? voices.Value ? " -Voices Add" : " -Voices Remove" : "") +
                " } catch { [Console]::Error.WriteLine($_.Exception.Message); exit 1 }");
            using (var process = Process.Start(info)) {
                var errors = process.StandardError.ReadToEndAsync();
                string output = process.StandardOutput.ReadToEnd(); process.WaitForExit();
                if (process.ExitCode != 0) throw new IOException(errors.Result.Trim());
                return output.Trim();
            }
        } finally {
            // Remove only files extracted by this invocation.
            foreach (string name in InstallFiles) File.Delete(Path.Combine(temp, name));
            File.Delete(Path.Combine(temp, Companion));
            if (Directory.Exists(Path.Combine(temp,"voices"))) {
                foreach (string name in VoiceFiles) File.Delete(Path.Combine(temp,"voices",name));
                Directory.Delete(Path.Combine(temp,"voices"));
            }
            Directory.Delete(temp);
        }
    }
    static string Hash(Stream stream)
    {
        using (var hash = SHA256.Create()) return BitConverter.ToString(hash.ComputeHash(stream)).Replace("-", "");
    }
    static string FileHash(string path)
    {
        using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            return Hash(stream);
    }
    static string PublicLine(string line)
    {
        if (Regex.IsMatch(line, @"(?i)([a-z]:[\\/]|\\\\|file://|https?://|[\w.+-]+@[\w.-]+\.[a-z]{2,})"))
            return "[line with a path or address omitted]";
        return line.Length > 350 ? line.Substring(0,350) : line;
    }
    const string DraftPrefix = "https://github.com/ItsMK1/florinida-fr/issues/new?template=playtest.yml&title=";
    const int MaxDraftUrl = 4000;
    internal static string DraftUrl(string title, string report)
    {
        if (String.IsNullOrWhiteSpace(title) || String.IsNullOrWhiteSpace(report) ||
            title.Length > MaxDraftUrl || report.Length > MaxDraftUrl) return null;
        string url = DraftPrefix + Uri.EscapeDataString(title) + "&report=" + Uri.EscapeDataString(report);
        return url.Length <= MaxDraftUrl ? url : null;
    }
    internal static string InitialDraft(string title, string full)
    {
        if (DraftUrl(title,full) != null) return full;
        // Limit only the automatically collected log excerpts, before the tester edits anything.
        string[] headings = {"Florinida FR.log", "Florinida FR-render.log"};
        string[] sections = full.Split(headings.Select(h => "\r\n"+h+"\r\n").ToArray(), StringSplitOptions.None);
        if (sections.Length != 3) return full;
        var result = new StringBuilder(sections[0]);
        for (int i=0; i<headings.Length; ++i) {
            result.AppendLine().AppendLine(headings[i]);
            var tail = new Stack<string>();
            int budget = 800;
            foreach (string line in sections[i+1].Split(new[]{"\r\n"},StringSplitOptions.RemoveEmptyEntries).Reverse()) {
                int cost = Uri.EscapeDataString(line).Length + 6;
                if (cost > budget) break;
                tail.Push(line); budget -= cost;
            }
            foreach (string line in tail) result.AppendLine(line);
        }
        return result.ToString();
    }
    static void LogTail(StringBuilder report, string file)
    {
        report.AppendLine().AppendLine(Path.GetFileName(file));
        if (!File.Exists(file)) { report.AppendLine("(no log yet)"); return; }
        using (var stream = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) {
            bool partial = stream.Length > 65536;
            if (partial) stream.Seek(-65536, SeekOrigin.End);
            using (var reader = new StreamReader(stream)) {
                if (partial) reader.ReadLine();
                var lines = new Queue<string>(); string line;
                while ((line = reader.ReadLine()) != null) {
                    if (lines.Count == 80) lines.Dequeue();
                    lines.Enqueue(PublicLine(line));
                }
                foreach (var entry in lines) report.AppendLine(entry);
            }
        }
    }
    internal static string Report(string root, string lastResult)
    {
        string launcher = Launcher(root);
        var text = new StringBuilder("Florinida FR playtest report\r\n");
        text.AppendLine("Setup version: " + Version).AppendLine("Collected (UTC): " + DateTime.UtcNow.ToString("u"))
            .AppendLine("Windows version: " + Environment.OSVersion.Version)
            .AppendLine("Launcher: " + (launcher ?? "unknown"))
            .AppendLine("Launcher version / active profile (Series X or S): [fill in]")
            .AppendLine("Feature / call / location: [fill in]").AppendLine("Steps from going on duty: 1. ... 2. ...")
            .AppendLine("Expected: ...").AppendLine("Observed: ...").AppendLine("Frequency (e.g. 2 of 3): ...")
            .AppendLine("Input device / other enabled mods: ...");
        if (!String.IsNullOrWhiteSpace(lastResult)) text.AppendLine("Last setup result: " + PublicLine(lastResult));
        if (launcher == null) return text.AppendLine("No recognized launcher folder selected.").ToString();
        var mods = Path.Combine(root, "mods");
        using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read))
            foreach (string name in new[]{Plugin, Renderer, "Florinida FR-streets.ini", "ViceHook.dll", "ViceMenu.asi"}) {
                string path = Path.Combine(mods, name);
                text.Append(name).Append(": ");
                try {
                    if (!File.Exists(path)) { text.AppendLine("missing"); continue; }
                    var digest = FileHash(path); var bundled = zip.GetEntry(name);
                    if (bundled != null) using (var stream = bundled.Open())
                        text.Append(Hash(stream) == digest ? Version + " verified, " : "different build, ");
                    text.AppendLine(digest);
                } catch (IOException) { text.AppendLine("unreadable"); } catch (UnauthorizedAccessException) { text.AppendLine("access denied"); }
            }
        foreach (var name in new[]{"Florinida FR.log","Florinida FR-render.log"}) {
            try { LogTail(text, Path.Combine(mods, name)); }
            catch (IOException) { text.AppendLine("(log unavailable)"); } catch (UnauthorizedAccessException) { text.AppendLine("(access denied)"); }
        }
        return text.ToString();
    }
    [STAThread] static int Main(string[] args)
    {
        try {
            if (args.Length == 0) {
                Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new SetupWindow()); return 0;
            }
            string code = null; bool? voices = null;
            foreach (var option in args.Where(a => a.StartsWith("--language=") || a=="--voices" || a=="--no-voices").ToArray()) {
                if (option=="--voices" || option=="--no-voices") voices = option=="--voices"; else code = option.Substring(11);
            }
            if (code != null && !LanguageCodes.Contains(code)) throw new ArgumentException("Unknown language. Use "+string.Join(", ",LanguageCodes)+".");
            args = args.Where(a => !a.StartsWith("--language=") && a!="--voices" && a!="--no-voices").ToArray();
            if (args.Length == 0) throw new ArgumentException("Use --language and --voices with --install or --update.");
            bool repair = args[0]=="--repair-vicehook";
            if (repair) {
                args=args.Skip(1).ToArray();
                if (args.Length<2 || (args[0]!="--install" && args[0]!="--update"))
                    throw new ArgumentException("Use --repair-vicehook with --install or --update.");
            }
            if (args.Length == 2 && args[0] == "--discover") {
                foreach (var root in Discover(args[1])) Console.WriteLine(root);
            } else if (args.Length == 3 && args[0] == "--report") {
                using (var file = new StreamWriter(new FileStream(args[2], FileMode.CreateNew)))
                    file.Write(Report(args[1], null));
            } else if ((args.Length == 2 || args.Length == 3) &&
                new[]{"--install","--update","--uninstall"}.Contains(args[0])) {
                string op = args[0].Substring(2);
                Console.WriteLine(Change(Char.ToUpperInvariant(op[0])+op.Substring(1), args[1], args.Length==3 ? args[2] : null, repair, voices));
                if (code != null && op != "uninstall") SetLanguage(args[1], code);
            } else throw new ArgumentException("Expected --install, --update, --uninstall, --discover or --report.");
            return 0;
        } catch (Exception e) {
            if (args.Length == 0) MessageBox.Show(e.Message, "Florinida FR Setup");
            else Console.Error.WriteLine(e.Message);
            return 1;
        }
    }
}
