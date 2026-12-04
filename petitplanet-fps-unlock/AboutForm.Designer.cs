namespace petitplanet_fps_unlock
{
    partial class AboutForm
    {
        /// <summary>
        /// Required designer variable.
        /// </summary>
        private System.ComponentModel.IContainer components = null;

        /// <summary>
        /// Clean up any resources being used.
        /// </summary>
        /// <param name="disposing">true if managed resources should be disposed; otherwise, false.</param>
        protected override void Dispose(bool disposing)
        {
            if (disposing && (components != null))
            {
                components.Dispose();
            }
            base.Dispose(disposing);
        }

        #region Windows Form Designer generated code

        /// <summary>
        /// Required method for Designer support - do not modify
        /// the contents of this method with the code editor.
        /// </summary>
        private void InitializeComponent()
        {
            LabelTitle = new Label();
            LabelDescription = new Label();
            LinkLabelRepo = new LinkLabel();
            SuspendLayout();
            //
            // LabelTitle
            //
            LabelTitle.Font = new Font("Segoe UI", 9F, FontStyle.Bold, GraphicsUnit.Point, 0);
            LabelTitle.Location = new Point(12, 9);
            LabelTitle.Name = "LabelTitle";
            LabelTitle.Size = new Size(320, 36);
            LabelTitle.TabIndex = 0;
            LabelTitle.Text = "Petit Planet FPS Unlocker\r\nv";
            LabelTitle.TextAlign = ContentAlignment.TopCenter;
            //
            // LabelDescription
            //
            LabelDescription.Location = new Point(12, 45);
            LabelDescription.Name = "LabelDescription";
            LabelDescription.Size = new Size(320, 20);
            LabelDescription.TabIndex = 1;
            LabelDescription.Text = "Based on Genshin FPS Unlocker (MIT License)";
            LabelDescription.TextAlign = ContentAlignment.MiddleCenter;
            //
            // LinkLabelRepo
            //
            LinkLabelRepo.Location = new Point(12, 65);
            LinkLabelRepo.Name = "LinkLabelRepo";
            LinkLabelRepo.Size = new Size(320, 20);
            LinkLabelRepo.TabIndex = 2;
            LinkLabelRepo.TabStop = true;
            LinkLabelRepo.Text = "https://github.com/34736384/petitplanet-fps-unlock";
            LinkLabelRepo.TextAlign = ContentAlignment.MiddleCenter;
            LinkLabelRepo.UseCompatibleTextRendering = true;
            LinkLabelRepo.LinkClicked += LinkLabelRepo_LinkClicked;
            //
            // AboutForm
            //
            AutoScaleDimensions = new SizeF(7F, 15F);
            AutoScaleMode = AutoScaleMode.Font;
            ClientSize = new Size(344, 101);
            Controls.Add(LinkLabelRepo);
            Controls.Add(LabelDescription);
            Controls.Add(LabelTitle);
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            Name = "AboutForm";
            ShowInTaskbar = false;
            StartPosition = FormStartPosition.CenterParent;
            Text = "About";
            Load += AboutForm_Load;
            ResumeLayout(false);
        }

        #endregion

        private Label LabelTitle;
        private Label LabelDescription;
        private LinkLabel LinkLabelRepo;
    }
}
