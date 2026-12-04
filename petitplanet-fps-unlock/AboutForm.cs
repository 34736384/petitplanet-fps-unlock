using System.Diagnostics;
using petitplanet_fps_unlock.Utility;

namespace petitplanet_fps_unlock
{
    public partial class AboutForm : Form
    {
        private const string RepoUrl = "https://github.com/34736384/petitplanet-fps-unlock";

        public AboutForm()
        {
            InitializeComponent();
            Localizer.Apply(this);
        }

        private void AboutForm_Load(object sender, EventArgs e)
        {
            LabelTitle.Text += Program.Version.ToString(3);
        }

        private void LinkLabelRepo_LinkClicked(object sender, LinkLabelLinkClickedEventArgs e)
        {
            Process.Start(new ProcessStartInfo { FileName = RepoUrl, UseShellExecute = true });
        }
    }
}
