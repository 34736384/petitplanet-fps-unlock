using petitplanet_fps_unlock.Model;
using petitplanet_fps_unlock.Resources;
using petitplanet_fps_unlock.Service;
using petitplanet_fps_unlock.Utility;

namespace petitplanet_fps_unlock
{
    public partial class MainForm : Form
    {
        private readonly ConfigService _configService;
        private readonly Config _config;
        private readonly ProcessService _processService;

        private Point _windowLocation;
        private Size _windowSize;
        private bool _notifyOnce;

        public MainForm(ConfigService configService, ProcessService processService)
        {
            InitializeComponent();
            Localizer.Apply(this);
            _configService = configService;
            _config = configService.Config;
            _processService = processService;
            _processService.AutoCloseRequested += () => BeginInvoke(Application.Exit);

            Icon = AppIcon.Create();
            NotifyIconMain.Icon = AppIcon.Create(SystemInformation.SmallIconSize);

            SetupBindings();
            UpdateFpsControls();
        }

        private void SetupBindings()
        {
            InputFPS.DataBindings.Add(nameof(InputFPS.Value), _config, nameof(Config.FPSTarget), true, DataSourceUpdateMode.OnPropertyChanged);
            SliderFPS.DataBindings.Add(nameof(SliderFPS.Value), _config, nameof(Config.FPSTarget), true, DataSourceUpdateMode.OnPropertyChanged);
            CBUnlimited.DataBindings.Add(nameof(CBUnlimited.Checked), _config, nameof(Config.UnlimitedFPS), true, DataSourceUpdateMode.OnPropertyChanged);
            CBAutoStart.DataBindings.Add(nameof(CBAutoStart.Checked), _config, nameof(Config.AutoStart), true, DataSourceUpdateMode.OnPropertyChanged);
        }

        private void UpdateFpsControls()
        {
            // read the check box, not the config: this handler is subscribed before the binding, so it runs before the config is updated
            InputFPS.Enabled = !CBUnlimited.Checked;
            SliderFPS.Enabled = !CBUnlimited.Checked;
        }

        private string FpsText => _config.UnlimitedFPS ? Strings.Unlimited : _config.FPSTarget.ToString();

        private void CBUnlimited_CheckedChanged(object sender, EventArgs e)
        {
            UpdateFpsControls();
        }

        private void MainForm_Load(object sender, EventArgs e)
        {
            CaptionFit.Apply(this);
            _windowLocation = Location;
            _windowSize = Size;

            if (_config.AutoStart)
                StartGame();
            else if (_config.StartMinimized)
                WindowState = FormWindowState.Minimized;
        }

        private void MainForm_FormClosing(object sender, FormClosingEventArgs e)
        {
            _configService.Save();
            NotifyIconMain.Visible = false;
        }

        private void MainForm_Resize(object sender, EventArgs e)
        {
            if (WindowState == FormWindowState.Minimized)
                NotifyAndHide();
        }

        private void BtnStartGame_Click(object sender, EventArgs e) => StartGame();

        private void StartGameMenuItem_Click(object sender, EventArgs e) => StartGame();

        private void StartGame()
        {
            if (!File.Exists(_config.GamePath))
                ShowSetupForm();

            if (_processService.StartGame())
                WindowState = FormWindowState.Minimized;
        }

        private void SettingsMenuItem_Click(object sender, EventArgs e)
        {
            using var settingsForm = new SettingsForm(_configService);
            settingsForm.ShowDialog(this);
        }

        private void SetupMenuItem_Click(object sender, EventArgs e) => ShowSetupForm();

        private void ShowSetupForm()
        {
            using var setupForm = new SetupForm(_configService);
            setupForm.ShowDialog(this);
        }

        private void AboutMenuItem_Click(object sender, EventArgs e)
        {
            using var aboutForm = new AboutForm();
            aboutForm.ShowDialog(this);
        }

        private void ExitMenuItem_Click(object sender, EventArgs e) => Application.Exit();

        private void NotifyIconMain_DoubleClick(object sender, EventArgs e) => RestoreFromTray();

        private void NotifyAndHide()
        {
            NotifyIconMain.Visible = true;
            NotifyIconMain.Text = string.Format(Strings.TrayTextFormat, FpsText);
            if (!_notifyOnce) {
                NotifyIconMain.ShowBalloonTip(500);
                _notifyOnce = true;
            }

            ShowInTaskbar = false;
            Hide();
        }

        public void RestoreFromTray()
        {
            if (InvokeRequired) {
                Invoke(RestoreFromTray);
                return;
            }

            WindowState = FormWindowState.Normal;
            ShowInTaskbar = true;
            TopMost = true;
            Show();
            Activate();
            TopMost = false;

            Location = _windowLocation;
            Size = _windowSize;
        }
    }
}
