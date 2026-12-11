using System;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

internal sealed class SetupWindow : Form
{
    readonly ComboBox folders = new ComboBox();
    readonly Label status = new Label();
    readonly Button install = new Button(), update = new Button(), remove = new Button();
    readonly Button browse = new Button(), report = new Button(), cancel = new Button();
    bool busy, confirmingRemoval;
    string lastResult;
    internal SetupWindow()
    {
        Text = "Florinida FR Setup " + Setup.Version;
        Icon = Icon.ExtractAssociatedIcon(typeof(SetupWindow).Assembly.Location);
        AutoScaleMode = AutoScaleMode.Dpi;
        Font = new Font("Segoe UI", 10);
        BackColor = Color.FromArgb(245,247,248);
        ClientSize = new Size(744, 504);
        FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        var banner = new PictureBox {Image = Setup.Artwork("banner"), SizeMode = PictureBoxSizeMode.Zoom,
            BackColor = Color.FromArgb(8,28,48)};
        banner.SetBounds(0,0,744,248); Controls.Add(banner);
        var label = new Label {Text="LARP launcher folder", AutoSize=true};
        label.Location = new Point(24,264); Controls.Add(label);
        folders.SetBounds(24,290,583,32); Controls.Add(folders);
        AddButton(browse, "Browse…", 618,288,100);
        browse.Click += delegate {
            using (var dialog = new FolderBrowserDialog {Description="Select the folder containing series-x.cmd or series-s.cmd", ShowNewFolderButton=false}) {
                if (Directory.Exists(folders.Text)) dialog.SelectedPath=folders.Text;
                if (dialog.ShowDialog(this)==DialogResult.OK) folders.Text=dialog.SelectedPath;
            }
        };
        AddButton(install,"Install",24,339,108); AddButton(update,"Update",143,339,108);
        AddButton(remove,"Uninstall",262,339,108); AddButton(report,"Create bug report…",523,339,195);
        AddButton(cancel,"Cancel",381,339,96);
        cancel.Click+=delegate {confirmingRemoval=false;RefreshActions();};
        install.Click += async delegate { await Apply("Install"); };
        update.Click += async delegate { await Apply("Update"); };
        remove.Click += async delegate { await Apply("Uninstall"); };
        report.Click += delegate { try { ShowReport(); } catch(Exception e) { MessageBox.Show(this,e.Message,Text); } };
        status.SetBounds(24,397,694,97); status.AccessibleRole=AccessibleRole.StatusBar; Controls.Add(status);
        folders.TextChanged += delegate { confirmingRemoval=false;lastResult=null;RefreshActions(); };
        FormClosing += delegate(object sender, FormClosingEventArgs e){ if(busy)e.Cancel=true; };
        foreach (var folder in Setup.Discover(AppDomain.CurrentDomain.BaseDirectory)) folders.Items.Add(folder);
        if (folders.Items.Count==1) folders.SelectedIndex=0;
        RefreshActions();
    }
    void AddButton(Button button,string title,int x,int y,int width)
    {
        button.Text=title; button.SetBounds(x,y,width,39); Controls.Add(button);
    }
    void RefreshActions()
    {
        bool valid=Setup.Valid(folders.Text), present=Setup.Installed(folders.Text);
        install.Enabled=!busy && valid && !present;
        update.Enabled=!busy && present && !confirmingRemoval;
        remove.Enabled=!busy && present;
        cancel.Visible=confirmingRemoval;
        remove.Text=confirmingRemoval?"Confirm":"Uninstall";
        folders.Enabled=browse.Enabled=report.Enabled=!busy;
        if (busy) return;
        if(confirmingRemoval){status.Text="Remove Florinida FR from the selected folder? Confirm to remove the plugin and HUD. Your settings, MDT records and shared runtime will be kept.";return;}
        status.Text=valid ? (present ? "Existing installation found. Update installs the bundled version, "+Setup.Version+". Close LARP before updating or uninstalling." :
            "Ready to install. Close LARP first. A fresh install downloads the verified ViceHook runtime if needed.") :
            (folders.Items.Count>1 && folders.Text.Length==0 ? "Multiple installations found. Select the one you want." :
             "Choose the folder containing series-x.cmd or series-s.cmd.");
    }
    async Task Apply(string action)
    {
        if(busy)return;
        string root=folders.Text;
        if(action=="Uninstall" && !confirmingRemoval){confirmingRemoval=true;RefreshActions();return;}
        confirmingRemoval=false;
        busy=true;RefreshActions();status.Text=action+" in progress…";UseWaitCursor=true;
        try {
            await Task.Run(()=>Setup.Change(action,root,null));
            Setup.Remember(root);
            lastResult= action=="Uninstall" ? "Uninstalled. Settings, records and shared runtime kept." :
                action=="Update" ? "Updated to "+Setup.Version+". Start your usual LARP launcher." :
                "Installed "+Setup.Version+". Start your usual LARP launcher.";
        } catch(Exception e) { lastResult=action+" failed. "+e.Message; }
        finally { busy=false;UseWaitCursor=false;RefreshActions();status.Text=lastResult; }
    }
    void ShowReport()
    {
        using(var form=new Form {Text="Review bug report",ClientSize=new Size(720,500),StartPosition=FormStartPosition.CenterParent})
        using(var details=new TextBox {Multiline=true,ScrollBars=ScrollBars.Both,WordWrap=false,Dock=DockStyle.Fill,
            Text=Setup.Report(folders.Text,lastResult),Font=new Font("Consolas",10)})
        using(var footer=new FlowLayoutPanel {Dock=DockStyle.Bottom,Height=44,FlowDirection=FlowDirection.RightToLeft})
        using(var save=new Button {Text="Save report…",AutoSize=true})
        using(var copy=new Button {Text="Copy",AutoSize=true})
        using(var note=new Label {Text="Fill in the steps and review the log excerpt before sharing.",Dock=DockStyle.Top,Height=30}) {
            copy.Click+=delegate { try {Clipboard.SetText(details.Text);} catch(Exception e){MessageBox.Show(form,e.Message);} };
            save.Click+=delegate {
                using(var dialog=new SaveFileDialog {Filter="Text report (*.txt)|*.txt",FileName="Florinida-FR-report-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+".txt"})
                    if(dialog.ShowDialog(form)==DialogResult.OK) {
                        try {File.WriteAllText(dialog.FileName,details.Text);form.Close();} catch(Exception e){MessageBox.Show(form,e.Message);}
                    }
            };
            footer.Controls.Add(save);footer.Controls.Add(copy);
            form.Controls.Add(details);form.Controls.Add(footer);form.Controls.Add(note);
            form.ShowDialog(this);
        }
    }
}
