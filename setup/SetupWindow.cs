using System;
using System.Drawing;
using System.Diagnostics;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

internal sealed class SetupWindow : Form
{
    readonly ComboBox folders = new ComboBox();
    readonly ComboBox languages = new ComboBox {Name="language",DropDownStyle=ComboBoxStyle.DropDownList};
    readonly CheckBox voices = new CheckBox {Name="voices"};
    readonly Label status = new Label(), folderLabel = new Label {AutoSize=true}, languageLabel = new Label {AutoSize=true};
    readonly LinkLabel notes = new LinkLabel();
    readonly Button install = new Button(), update = new Button(), remove = new Button();
    readonly Button browse = new Button(), report = new Button(), cancel = new Button();
    bool busy, confirmingRemoval, confirmingRepair, turning;
    Func<Func<string,string>,string> lastResult; // said again when the language changes, and in English for the bug report
    readonly Action<string> openDraft;
    internal SetupWindow() : this(url => Process.Start(new ProcessStartInfo(url) {UseShellExecute=true})) { }
    internal SetupWindow(Action<string> openDraft)
    {
        this.openDraft=openDraft;
        Icon = Icon.ExtractAssociatedIcon(typeof(SetupWindow).Assembly.Location);
        AutoScaleMode = AutoScaleMode.Dpi;
        Font = new Font("Segoe UI", 10);
        BackColor = Color.FromArgb(245,247,248);
        ClientSize = new Size(744, 568);
        FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        var banner = new PictureBox {Image = Setup.Artwork("banner"), SizeMode = PictureBoxSizeMode.Zoom,
            BackColor = Color.FromArgb(8,28,48)};
        banner.SetBounds(0,0,744,248); Controls.Add(banner);
        folderLabel.Location = new Point(24,264); Controls.Add(folderLabel);
        notes.TextAlign=ContentAlignment.MiddleRight;notes.SetBounds(458,260,260,26);
        notes.LinkClicked+=delegate {try {ShowNotes();} catch(Exception e){Tell(this,Setup.T(e.Message));}};
        Controls.Add(notes);
        folders.RightToLeft=RightToLeft.No; // paths
        folders.SetBounds(24,290,573,32); Controls.Add(folders);
        AddButton(browse,608,288,110);
        browse.Click += delegate {
            using (var dialog = new FolderBrowserDialog {Description=Setup.T(Setup.ChooseLauncher), ShowNewFolderButton=false}) {
                if (Directory.Exists(folders.Text)) dialog.SelectedPath=folders.Text;
                if (dialog.ShowDialog(this)==DialogResult.OK) folders.Text=dialog.SelectedPath;
            }
        };
        languageLabel.Location=new Point(24,338); Controls.Add(languageLabel);
        languages.Items.AddRange(Setup.LanguageNames); languages.SetBounds(104,334,150,32); Controls.Add(languages);
        // Rebuilding the window for Arabic must wait until the box is done with its own click.
        languages.SelectedIndexChanged += delegate { if(IsHandleCreated)BeginInvoke(new Action(ShowTexts));else ShowTexts(); };
        voices.SetBounds(276,326,442,60); voices.CheckAlign=voices.TextAlign=ContentAlignment.TopLeft;
        voices.Visible=Setup.HasVoices; Controls.Add(voices);
        AddButton(install,24,391,108); AddButton(update,143,391,108);
        AddButton(remove,262,391,108); AddButton(report,523,391,195);
        AddButton(cancel,381,391,96);
        cancel.Click+=delegate {confirmingRemoval=confirmingRepair=false;RefreshActions();};
        install.Click += async delegate { await Apply("Install"); };
        update.Click += async delegate { await Apply("Update"); };
        remove.Click += async delegate { await Apply("Uninstall"); };
        report.Click += delegate { try { ShowReport(); } catch(Exception e) { Tell(this,Setup.T(e.Message)); } };
        status.SetBounds(24,449,694,109); status.AccessibleRole=AccessibleRole.StatusBar; Controls.Add(status);
        folders.TextChanged += delegate { if(turning)return;confirmingRemoval=confirmingRepair=false;lastResult=null;if(Setup.Installed(folders.Text))ShowChoices();RefreshActions(); };
        FormClosing += delegate(object sender, FormClosingEventArgs e){ if(busy)e.Cancel=true; };
        foreach (var folder in Setup.Discover(AppDomain.CurrentDomain.BaseDirectory)) folders.Items.Add(folder);
        if (folders.Items.Count==1) folders.SelectedIndex=0;
        ShowChoices();RefreshActions();
    }
    // Every fixed text of the window, in the language of the box.
    void ShowTexts()
    {
        bool result=lastResult!=null && status.Text==lastResult(Setup.T);
        Setup.ShowIn(languages.SelectedIndex);
        // Turning the window for Arabic rebuilds the folder box, which then shows the entry last picked from its list.
        string folder=folders.Text;
        turning=true;Mirror(this);folders.Text=folder;turning=false;
        Text=string.Format(Setup.T("Florinida FR Setup {0}"),Setup.Version);
        folderLabel.Text=Setup.T("Folder of your runner");
        notes.Text=string.Format(Setup.T("Release notes for {0}"),Setup.Version);
        browse.Text=Setup.T("Browse…");
        languageLabel.Text=Setup.T("Language");
        voices.Text=Setup.T("Add AI voices (optional). You talk to people with your microphone. Needs your own free Gemini key. What you say is sent to Google.");
        report.Text=Setup.T("Create bug report…");
        cancel.Text=Setup.T("Cancel");
        RefreshActions();
        if(result)status.Text=lastResult(Setup.T);
    }
    void Mirror(Form form)
    {
        bool arabic=Setup.LanguageCodes[languages.SelectedIndex]=="ar";
        form.RightToLeft=arabic?RightToLeft.Yes:RightToLeft.No;form.RightToLeftLayout=arabic;
    }
    DialogResult Tell(Form owner,string text,MessageBoxButtons buttons=MessageBoxButtons.OK,MessageBoxIcon icon=MessageBoxIcon.None,
        MessageBoxDefaultButton preset=MessageBoxDefaultButton.Button1)
    {
        return MessageBox.Show(owner,text,Text,buttons,icon,preset,
            RightToLeft==RightToLeft.Yes ? MessageBoxOptions.RtlReading|MessageBoxOptions.RightAlign : 0);
    }
    // What the selected folder has now.
    void ShowChoices()
    {
        languages.SelectedIndex=Setup.CurrentLanguage(folders.Text);
        voices.Checked=Setup.VoicesInstalled(folders.Text);
    }
    void AddButton(Button button,int x,int y,int width)
    {
        button.SetBounds(x,y,width,39); Controls.Add(button);
    }
    void RefreshActions()
    {
        string launcher=Setup.Launcher(folders.Text);
        bool valid=launcher!=null, present=Setup.Installed(folders.Text);
        install.Enabled=!busy && valid && !present;
        update.Enabled=!busy && present && !confirmingRemoval;
        remove.Enabled=!busy && present && !confirmingRepair;
        cancel.Visible=confirmingRemoval || confirmingRepair;
        install.Text=Setup.T(confirmingRepair && !present ? "Repair" : "Install");
        update.Text=Setup.T(confirmingRepair && present ? "Repair" : "Update");
        remove.Text=Setup.T(confirmingRemoval?"Confirm":"Uninstall");
        folders.Enabled=browse.Enabled=report.Enabled=notes.Enabled=languages.Enabled=voices.Enabled=!busy;
        if (busy) return;
        if(confirmingRemoval){status.Text=Setup.T("Remove Florinida FR from the selected folder? Confirm to remove the plugin, HUD, VIbrant FR companion and the AI voices added by Setup. Your settings, MDT records and shared runtime will be kept.");return;}
        if(!valid){
            status.Text=Setup.T(folders.Items.Count>1 && folders.Text.Length==0 ?
                "Multiple installations found. Select the one you want." : Setup.ChooseLauncher);
            return;
        }
        string dependency=File.Exists(Path.Combine(folders.Text,"mods","ViceMenu.asi")) ?
            Setup.T("ViceMenu detected. Setup will check ViceHook and ask before replacing a shared DLL.") :
            File.Exists(Path.Combine(folders.Text,"mods","ViceHook.dll")) ?
            Setup.T("Setup will keep your existing ViceHook.") : Setup.HasCompanion ?
            Setup.T("Setup will download and verify ViceHook 0.15.0 (VISE, for VIbrant FR), unless the extra mods folder already has it.") :
            string.Format(Setup.T("Setup will download and verify ViceHook {0}."),launcher=="VODKA" ? "0.3.3" : "0.3.2");
        status.Text=string.Format(Setup.T(present ? "{0} detected. Close the game and launcher before updating or uninstalling." :
                "{0} detected. Close the game and launcher before installing."),launcher)+
            Environment.NewLine+dependency+
            (launcher=="LARP Frontier" ? Environment.NewLine+Setup.T("Setup enables trainer input in env.ini unless you already set a preference.") : "");
    }
    async Task Apply(string action)
    {
        if(busy)return;
        string root=folders.Text;
        string launcher=Setup.Launcher(root);
        if(action=="Uninstall" && !confirmingRemoval){confirmingRemoval=true;RefreshActions();return;}
        bool repair=confirmingRepair;
        confirmingRemoval=confirmingRepair=false;
        string language=Setup.LanguageCodes[languages.SelectedIndex];
        bool? speak=Setup.HasVoices ? voices.Checked : (bool?)null;
        busy=true;RefreshActions();UseWaitCursor=true;
        status.Text=Setup.T(action=="Install" ? "Install in progress…" : action=="Update" ? "Update in progress…" : "Uninstall in progress…");
        try {
            string output=await Task.Run(()=>Setup.Change(action,root,null,repair,speak));
            if(action!="Uninstall")Setup.SetLanguage(root,language);
            Setup.Remember(root);
            lastResult=t=> action=="Uninstall" ? t("Uninstalled. Settings, records and shared runtime kept.") :
                string.Format(t(action=="Update" ? "Updated to {0}." : "Installed {0}."),Setup.Version)+" "+
                (output.Contains("ViceHook repaired.") ? t("ViceHook 0.9.1 installed. The old DLL is in mods as a .bak file.")+" " : "")+
                t(launcher=="VODKA" ? "Enable native mods in VODKA. Check the extra mods folder for duplicate copies before launching." :
                    launcher=="LARP Frontier" ? "Start LARP Frontier and press T in free roam." :
                    "Start the game the way you usually do.")+
                (speak==true ? " "+t("Voices: press F1 in the game to add your Gemini key, then hold B to talk.") : "");
            if(action=="Uninstall")voices.Checked=Setup.VoicesInstalled(root); // the window keeps its language
        } catch(Exception e) {
            bool offer=confirmingRepair=!repair && action!="Uninstall" && e.Message.StartsWith("ViceHook repair available.",StringComparison.Ordinal);
            lastResult=t=> offer ? t(e.Message) : string.Format(t(action=="Install" ? "Install failed. {0}" :
                action=="Update" ? "Update failed. {0}" : "Uninstall failed. {0}"),t(e.Message));
        }
        finally { busy=false;UseWaitCursor=false;RefreshActions();status.Text=lastResult(Setup.T); }
    }
    void ShowNotes()
    {
        using(var form=new Form {Text=notes.Text,ClientSize=new Size(720,540),MinimumSize=new Size(400,320),
            StartPosition=FormStartPosition.CenterParent,BackColor=Color.White,Padding=new Padding(20)})
        using(var heading=new Font(Font,FontStyle.Bold))
        using(var body=new RichTextBox {AccessibleName=Setup.T("Release notes"),RightToLeft=RightToLeft.No,Dock=DockStyle.Fill,
            ReadOnly=true,DetectUrls=false,BackColor=Color.White,BorderStyle=BorderStyle.None,Font=Font})
        using(var close=new Button {Text=Setup.T("Close"),Dock=DockStyle.Bottom,Height=36,DialogResult=DialogResult.OK})
        using(var source=new StringReader(Setup.ReleaseNotes())) {
            string line;
            while((line=source.ReadLine())!=null){
                bool title=line.StartsWith("#");
                if(title)line=line.TrimStart('#',' ');
                if(line.StartsWith("- "))line="\u2022  "+line.Substring(2);
                body.SelectionFont=title?heading:Font;
                body.SelectionColor=title?Color.FromArgb(8,71,103):Color.FromArgb(34,46,58);
                body.AppendText(line.Replace("**","").Replace("\u0060","")+"\n");
            }
            Mirror(form);body.Select(0,0);form.Controls.Add(body);form.Controls.Add(close);
            form.CancelButton=close;form.ShowDialog(this);
        }
    }
    void ShowReport()
    {
        if(Setup.Launcher(folders.Text)==null && Tell(this,Setup.T("No game folder is selected, so the report will have no log and will be hard to act on. Select your game folder first.")+
            "\n\n"+Setup.T("Create it without a log anyway?"),MessageBoxButtons.YesNo,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
        string title="[Playtest] Florinida FR "+Setup.Version;
        string full=Setup.Report(folders.Text,lastResult==null?null:lastResult(english=>english));
        string draft=Setup.InitialDraft(title,full);
        using(var form=new Form {Text=Setup.T("Review bug report"),ClientSize=new Size(720,500),StartPosition=FormStartPosition.CenterParent})
        using(var details=new TextBox {Multiline=true,ScrollBars=ScrollBars.Both,WordWrap=false,Dock=DockStyle.Fill,
            Text=draft,Font=new Font("Consolas",10),AccessibleName=Setup.T("Report"),RightToLeft=RightToLeft.No})
        using(var subject=new TextBox {Text=title,Dock=DockStyle.Top,MaxLength=150,AccessibleName=Setup.T("GitHub issue title"),RightToLeft=RightToLeft.No})
        using(var footer=new FlowLayoutPanel {Dock=DockStyle.Bottom,Height=44,FlowDirection=FlowDirection.RightToLeft})
        using(var save=new Button {Text=Setup.T("Save report…"),AutoSize=true})
        using(var copy=new Button {Text=Setup.T("Copy"),AutoSize=true})
        using(var submit=new Button {Text=Setup.T("Submit to GitHub"),AutoSize=true})
        using(var extended=new Button {Text=Setup.T("Save full diagnostics…"),AutoSize=true,Visible=draft!=full})
        using(var note=new Label {Dock=DockStyle.Top,Height=45}) {
            Mirror(form);
            Action refresh=delegate {
                submit.Enabled=Setup.DraftUrl(subject.Text,details.Text)!=null;
                note.Text=submit.Enabled ? Setup.T("Review the title and report. Submit to GitHub opens them in your browser for final review and posting.")+
                    (draft==full?"":" "+Setup.T("Recent log lines are shown; full diagnostics can be saved.")) :
                    Setup.T("Enter a title and report that fit in a browser link. Shorten long text or save the report to attach on GitHub.");
            };
            subject.TextChanged+=delegate {refresh();}; details.TextChanged+=delegate {refresh();}; refresh();
            submit.Click+=delegate {
                string url=Setup.DraftUrl(subject.Text,details.Text);
                if(url==null)return;
                try {openDraft(url);} catch(Exception e){Tell(form,string.Format(Setup.T("Could not open the browser. {0}"),e.Message));}
            };
            copy.Click+=delegate { try {Clipboard.SetText(details.Text);} catch(Exception e){Tell(form,e.Message);} };
            Action<string> saveText=delegate(string contents) {
                using(var dialog=new SaveFileDialog {Filter=Setup.T("Text report")+" (*.txt)|*.txt",FileName="Florinida-FR-report-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+".txt"})
                    if(dialog.ShowDialog(form)==DialogResult.OK) {
                        try {File.WriteAllText(dialog.FileName,contents);} catch(Exception e){Tell(form,e.Message);}
                    }
            };
            save.Click+=delegate {saveText(details.Text);};
            extended.Click+=delegate {saveText(full);};
            footer.Controls.Add(submit);footer.Controls.Add(save);footer.Controls.Add(copy);footer.Controls.Add(extended);
            form.Controls.Add(details);form.Controls.Add(footer);form.Controls.Add(subject);form.Controls.Add(note);
            form.ShowDialog(this);
        }
    }
}
