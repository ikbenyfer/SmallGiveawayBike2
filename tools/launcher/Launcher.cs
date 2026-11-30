// Small Giveaway Bike - launcher (één exe) voor deel 1 en deel 2.
// Installeert, werkt bij, start en verwijdert de spellen. Haalt releases van GitHub (openbare repo's, geen login).
// Bouwen (Windows):  csc /target:winexe /win32icon:app.ico /r:System.Web.Extensions.dll /r:System.IO.Compression.dll
//                        /r:System.IO.Compression.FileSystem.dll /resource:logo1.png /resource:logo2.png /resource:bg1.jpg
//                        /resource:bg2.jpg /out:SmallGiveawayBikeLauncher.exe Launcher.cs
// Bouwen (Linux/CI): mcs met dezelfde opties (zie .github/workflows/build.yml).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Reflection;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Forms;

[assembly: AssemblyTitle("Small Giveaway Bike Launcher")]
[assembly: AssemblyDescription("Launcher voor Small Giveaway Bike 1 en 2: installeren, bijwerken en spelen")]
[assembly: AssemblyCompany("ikbenyfer")]
[assembly: AssemblyProduct("Small Giveaway Bike")]
[assembly: AssemblyCopyright("ikbenyfer 2026")]
[assembly: AssemblyVersion("1.0.0.0")]
[assembly: AssemblyFileVersion("1.0.0.0")]
[assembly: AssemblyInformationalVersion("1.0.0")]

namespace SGBLauncher
{
    class Game
    {
        public string Key, Title, Sub, Repo, Exe, Logo, Bg;
        public string Root, GameDir, VerFile;
        public Image LogoImg, BgImg;
        // toestand (wordt vanuit de achtergrond-thread gezet, getekend in de UI-thread)
        public volatile bool Busy;
        public string Latest = "", Notes = "", AssetUrl = "", Status = "Zoeken naar updates...";
        public float Progress = -1;
        public bool Checked;

        public string Installed()
        {
            try { return File.Exists(VerFile) ? File.ReadAllText(VerFile).Trim() : ""; } catch { return ""; }
        }
        public string ExePath()
        {
            if (!Directory.Exists(GameDir)) return null;
            string[] f = Directory.GetFiles(GameDir, Exe, SearchOption.AllDirectories);
            return f.Length > 0 ? f[0] : null;
        }
        public bool HasUpdate() { return Latest != "" && ExePath() != null && Installed() != Latest; }
    }

    class Btn
    {
        public RectangleF R;
        public string Text;
        public int Kind;        // 0 = hoofdknop, 1 = gewoon, 2 = gevaarlijk (verwijderen), 3 = venster, 4 = tegel
        public bool Enabled = true;
        public Action Click;
    }

    class MainForm : Form
    {
        readonly List<Game> games = new List<Game>();
        Game sel;
        readonly List<Btn> btns = new List<Btn>();
        Btn hover;
        Point dragFrom;
        bool dragging;
        readonly System.Windows.Forms.Timer anim = new System.Windows.Forms.Timer();
        float pulse;
        readonly TextBox notes = new TextBox();

        static readonly Color BgDark = Color.FromArgb(12, 13, 18);
        static readonly Color Side = Color.FromArgb(18, 20, 27);
        static readonly Color Panel = Color.FromArgb(24, 27, 36);
        static readonly Color Accent = Color.FromArgb(226, 74, 48);
        static readonly Color Gold = Color.FromArgb(240, 186, 70);
        static readonly Color Text1 = Color.FromArgb(236, 238, 242);
        static readonly Color Text2 = Color.FromArgb(150, 156, 170);

        const int W = 1080, H = 660, SIDE = 250, TOP = 42;

        public MainForm()
        {
            Text = "Small Giveaway Bike";
            FormBorderStyle = FormBorderStyle.None;
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(W, H);
            DoubleBuffered = true;
            BackColor = BgDark;
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }

            string la = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            games.Add(MakeGame("2", "Small Giveaway Bike II", "Big Giveaway City", "ikbenyfer/SmallGiveawayBike2", "SmallGiveawayBike2.exe", "logo2.png", "bg2.jpg", Path.Combine(la, "SmallGiveawayBike2")));
            games.Add(MakeGame("1", "Small Giveaway Bike 1", "Het origineel", "ikbenyfer/SmallGiveawayBike1", "SmallGiveawayBike1.exe", "logo1.png", "bg1.jpg", Path.Combine(la, "SmallGiveawayBike1")));
            sel = games[0];

            notes.Multiline = true;
            notes.ReadOnly = true;
            notes.BorderStyle = BorderStyle.None;
            notes.ScrollBars = ScrollBars.Vertical;
            notes.BackColor = Panel;
            notes.ForeColor = Text2;
            notes.Font = new Font("Segoe UI", 9.5f);
            notes.TabStop = false;
            Controls.Add(notes);

            anim.Interval = 33;
            anim.Tick += delegate { pulse += 0.05f; if (AnyBusy()) Invalidate(); };
            anim.Start();

            Relayout();
            Shown += delegate { foreach (Game g in games) StartCheck(g); };
        }

        Game MakeGame(string key, string title, string sub, string repo, string exe, string logo, string bg, string root)
        {
            Game g = new Game();
            g.Key = key; g.Title = title; g.Sub = sub; g.Repo = repo; g.Exe = exe; g.Logo = logo; g.Bg = bg;
            g.Root = root; g.GameDir = Path.Combine(root, "game"); g.VerFile = Path.Combine(root, "version.txt");
            g.LogoImg = Res(logo); g.BgImg = Res(bg);
            return g;
        }

        static Image Res(string name)
        {
            Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
            return s != null ? Image.FromStream(s) : null;
        }

        bool AnyBusy() { foreach (Game g in games) if (g.Busy) return true; return false; }

        // ------------------------------------------------------------------ knoppen
        void Relayout()
        {
            btns.Clear();
            Btn close = new Btn { R = new RectangleF(W - 46, 0, 46, TOP), Text = "✕", Kind = 3, Click = Close };
            Btn min = new Btn { R = new RectangleF(W - 92, 0, 46, TOP), Text = "—", Kind = 3, Click = delegate { WindowState = FormWindowState.Minimized; } };
            btns.Add(close); btns.Add(min);
            for (int i = 0; i < games.Count; i++)
            {
                Game g = games[i];
                btns.Add(new Btn { R = new RectangleF(14, TOP + 56 + i * 118, SIDE - 28, 106), Text = g.Key, Kind = 4, Click = delegate { sel = g; Relayout(); Invalidate(); } });
            }
            float bx = SIDE + 36, by = H - 92;
            Btn main = new Btn { R = new RectangleF(bx, by, 250, 58), Kind = 0 };
            string exe = sel.ExePath();
            if (sel.Busy) { main.Text = "BEZIG..."; main.Enabled = false; }
            else if (exe == null) { main.Text = "INSTALLEREN"; main.Click = delegate { StartInstall(sel); }; main.Enabled = sel.AssetUrl != ""; }
            else if (sel.HasUpdate()) { main.Text = "BIJWERKEN"; main.Click = delegate { StartInstall(sel); }; }
            else { main.Text = "SPELEN"; main.Click = delegate { Play(sel); }; }
            btns.Add(main);
            btns.Add(new Btn { R = new RectangleF(bx + 266, by + 9, 150, 40), Text = "Updates zoeken", Kind = 1, Enabled = !sel.Busy, Click = delegate { StartCheck(sel); } });
            btns.Add(new Btn { R = new RectangleF(bx + 426, by + 9, 120, 40), Text = "Map openen", Kind = 1, Click = delegate { Directory.CreateDirectory(sel.Root); Process.Start("explorer.exe", "\"" + sel.Root + "\""); } });
            btns.Add(new Btn { R = new RectangleF(bx + 556, by + 9, 130, 40), Text = "Verwijderen", Kind = 2, Enabled = exe != null && !sel.Busy, Click = delegate { Uninstall(sel); } });
            notes.SetBounds(W - 330 + 16, TOP + 74, 330 - 52, H - TOP - 74 - 120);
            notes.Text = sel.Notes != "" ? sel.Notes : "Nog geen informatie over de nieuwste versie.";
        }

        void Refresh2() { if (InvokeRequired) BeginInvoke((Action)Refresh2); else { Relayout(); Invalidate(); } }

        // ------------------------------------------------------------------ GitHub
        static HttpWebRequest Req(string url, string accept)
        {
            HttpWebRequest r = (HttpWebRequest)WebRequest.Create(url);
            r.UserAgent = "SGB-launcher";
            r.Accept = accept;
            r.AllowAutoRedirect = true;
            r.Timeout = 30000;
            return r;
        }

        void StartCheck(Game g)
        {
            if (g.Busy) return;
            g.Busy = true; g.Status = "Zoeken naar updates..."; g.Progress = -1;
            Refresh2();
            new Thread(delegate ()
            {
                try
                {
                    string json;
                    using (WebResponse resp = Req("https://api.github.com/repos/" + g.Repo + "/releases/latest", "application/vnd.github+json").GetResponse())
                    using (StreamReader sr = new StreamReader(resp.GetResponseStream())) json = sr.ReadToEnd();
                    var js = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };
                    var rel = js.Deserialize<Dictionary<string, object>>(json);
                    g.Latest = (string)rel["tag_name"];
                    string body = rel.ContainsKey("body") && rel["body"] != null ? (string)rel["body"] : "";
                    g.Notes = "NIEUWSTE VERSIE " + g.Latest + "\r\n\r\n" + CleanMd(body);
                    g.AssetUrl = "";
                    foreach (object o in (System.Collections.ArrayList)rel["assets"])
                    {
                        var a = (Dictionary<string, object>)o;
                        string n = (string)a["name"];
                        if (n.Contains("Windows") && n.EndsWith(".zip")) { g.AssetUrl = (string)a["url"]; break; }
                    }
                    g.Checked = true;
                    string have = g.Installed();
                    if (g.ExePath() == null) g.Status = "Niet geïnstalleerd  ·  " + g.Latest + " beschikbaar";
                    else if (have == g.Latest) g.Status = "Je hebt de nieuwste versie (" + have + ")";
                    else { g.Busy = false; DoInstall(g); return; }   // geïnstalleerd en verouderd: meteen bijwerken
                }
                catch (Exception e)
                {
                    g.Status = g.ExePath() != null ? "Offline of geen antwoord - je speelt " + g.Installed() : "Kon niet zoeken: " + e.Message;
                }
                g.Busy = false;
                Refresh2();
            }) { IsBackground = true }.Start();
        }

        static string CleanMd(string s)
        {
            s = s.Replace("\r\n", "\n");
            var lines = new List<string>();
            foreach (string l0 in s.Split('\n'))
            {
                string l = l0.Replace("**", "").Replace("`", "");
                if (l.StartsWith("![")) continue;
                if (l.StartsWith("|---")) continue;
                if (l.StartsWith("# ")) l = l.Substring(2).ToUpper();
                else if (l.StartsWith("## ")) l = "\n" + l.Substring(3).ToUpper();
                else if (l.TrimStart().StartsWith("- ")) l = l.Replace("- ", "•  ");
                lines.Add(l);
            }
            return string.Join("\r\n", lines.ToArray()).Replace("\n\n\n", "\n\n");
        }

        void StartInstall(Game g)
        {
            if (g.Busy || g.AssetUrl == "") return;
            new Thread(delegate () { DoInstall(g); }) { IsBackground = true }.Start();
        }

        void DoInstall(Game g)
        {
            g.Busy = true; g.Progress = 0; g.Status = "Downloaden...";
            Refresh2();
            string zip = Path.Combine(g.Root, "download.zip"), tmp = Path.Combine(g.Root, "new");
            try
            {
                Directory.CreateDirectory(g.Root);
                using (WebResponse resp = Req(g.AssetUrl, "application/octet-stream").GetResponse())
                using (Stream inp = resp.GetResponseStream())
                using (FileStream outp = File.Create(zip))
                {
                    long total = resp.ContentLength, done = 0;
                    byte[] buf = new byte[1 << 18];
                    int n;
                    long last = 0;
                    while ((n = inp.Read(buf, 0, buf.Length)) > 0)
                    {
                        outp.Write(buf, 0, n);
                        done += n;
                        if (total > 0) g.Progress = (float)done / total;
                        if (done - last > (1 << 20)) { last = done; g.Status = string.Format("Downloaden...  {0:0.0} / {1:0.0} MB", done / 1048576.0, total / 1048576.0); Refresh2(); }
                    }
                }
                g.Status = "Uitpakken..."; g.Progress = 1; Refresh2();
                if (Directory.Exists(tmp)) Directory.Delete(tmp, true);
                ZipFile.ExtractToDirectory(zip, tmp);
                if (Directory.Exists(g.GameDir)) Directory.Delete(g.GameDir, true);
                Directory.Move(tmp, g.GameDir);
                File.Delete(zip);
                File.WriteAllText(g.VerFile, g.Latest);
                g.Status = "Klaar om te spelen  ·  " + g.Latest;
            }
            catch (Exception e)
            {
                g.Status = "Installeren lukte niet: " + e.Message;
                try { if (File.Exists(zip)) File.Delete(zip); } catch { }
            }
            g.Progress = -1;
            g.Busy = false;
            Refresh2();
        }

        void Play(Game g)
        {
            string exe = g.ExePath();
            if (exe == null) return;
            ProcessStartInfo psi = new ProcessStartInfo(exe);
            psi.WorkingDirectory = Path.GetDirectoryName(exe);
            Process.Start(psi);
            Close();
        }

        void Uninstall(Game g)
        {
            DialogResult r = MessageBox.Show(this,
                g.Title + " verwijderen?\n\nDe spelbestanden worden van deze pc gehaald. Je opslag en instellingen blijven bewaard; installeer je het later opnieuw, dan ga je verder waar je was.",
                "Verwijderen", MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2);
            if (r != DialogResult.Yes) return;
            try
            {
                if (Directory.Exists(g.GameDir)) Directory.Delete(g.GameDir, true);
                if (File.Exists(g.VerFile)) File.Delete(g.VerFile);
                g.Status = "Verwijderd" + (g.Latest != "" ? "  ·  " + g.Latest + " beschikbaar" : "");
            }
            catch (Exception e) { g.Status = "Verwijderen lukte niet (draait het spel nog?): " + e.Message; }
            Refresh2();
        }

        // ------------------------------------------------------------------ tekenen
        static GraphicsPath Round(RectangleF r, float rad)
        {
            GraphicsPath p = new GraphicsPath();
            float d = rad * 2;
            p.AddArc(r.X, r.Y, d, d, 180, 90);
            p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
            p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
            p.CloseFigure();
            return p;
        }

        static void Cover(Graphics gr, Image img, RectangleF dst)
        {
            if (img == null) return;
            float s = Math.Max(dst.Width / img.Width, dst.Height / img.Height);
            float w = img.Width * s, h = img.Height * s;
            gr.DrawImage(img, dst.X + (dst.Width - w) / 2, dst.Y + (dst.Height - h) / 2, w, h);
        }

        static void Fit(Graphics gr, Image img, RectangleF box)
        {
            if (img == null) return;
            float s = Math.Min(box.Width / img.Width, box.Height / img.Height);
            gr.DrawImage(img, box.X, box.Y + (box.Height - img.Height * s) / 2, img.Width * s, img.Height * s);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics gr = e.Graphics;
            gr.SmoothingMode = SmoothingMode.AntiAlias;
            gr.InterpolationMode = InterpolationMode.HighQualityBicubic;
            gr.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;

            // achtergrond van het gekozen spel, met verloop naar donker
            RectangleF hero = new RectangleF(SIDE, 0, W - SIDE, H);
            gr.SetClip(hero);
            Cover(gr, sel.BgImg, hero);
            using (var lg = new LinearGradientBrush(hero, Color.FromArgb(70, 8, 9, 12), Color.FromArgb(250, 10, 11, 15), LinearGradientMode.Vertical))
            {
                ColorBlend cb = new ColorBlend(3);
                cb.Colors = new[] { Color.FromArgb(90, 8, 9, 12), Color.FromArgb(150, 8, 9, 12), Color.FromArgb(252, 10, 11, 15) };
                cb.Positions = new[] { 0f, 0.45f, 1f };
                lg.InterpolationColors = cb;
                gr.FillRectangle(lg, hero);
            }
            using (var lg2 = new LinearGradientBrush(hero, Color.FromArgb(200, 10, 11, 15), Color.FromArgb(0, 10, 11, 15), LinearGradientMode.Horizontal))
                gr.FillRectangle(lg2, new RectangleF(SIDE, 0, 220, H));
            gr.ResetClip();

            // logo en titel
            Fit(gr, sel.LogoImg, new RectangleF(SIDE + 36, TOP + 40, 520, 230));
            using (Font f = new Font("Segoe UI Semibold", 22f))
            using (Brush b = new SolidBrush(Text1)) gr.DrawString(sel.Title.ToUpper(), f, b, SIDE + 34, H - 236);
            using (Font f = new Font("Segoe UI", 11f))
            using (Brush b = new SolidBrush(Gold)) gr.DrawString(sel.Sub.ToUpper() + "   ·   " + (sel.Installed() != "" ? "geïnstalleerd: " + sel.Installed() : "niet geïnstalleerd"), f, b, SIDE + 38, H - 194);

            // status en voortgang
            using (Font f = new Font("Segoe UI", 10f))
            using (Brush b = new SolidBrush(Text2)) gr.DrawString(sel.Status, f, b, SIDE + 38, H - 160);
            RectangleF pb = new RectangleF(SIDE + 38, H - 130, 650, 8);
            using (GraphicsPath p = Round(pb, 4)) using (Brush b = new SolidBrush(Color.FromArgb(50, 255, 255, 255))) gr.FillPath(b, p);
            if (sel.Busy)
            {
                float fr = sel.Progress >= 0 ? sel.Progress : 0.25f;
                float x0 = sel.Progress >= 0 ? 0 : (float)((Math.Sin(pulse) * 0.5 + 0.5) * 0.75);
                RectangleF fill = new RectangleF(pb.X + pb.Width * x0, pb.Y, Math.Max(8, pb.Width * fr), pb.Height);
                using (GraphicsPath p = Round(fill, 4))
                using (var lb = new LinearGradientBrush(fill, Accent, Gold, LinearGradientMode.Horizontal)) gr.FillPath(lb, p);
            }

            // notities-paneel
            RectangleF np = new RectangleF(W - 330, TOP + 30, 306, H - TOP - 30 - 112);
            using (GraphicsPath p = Round(np, 10)) using (Brush b = new SolidBrush(Color.FromArgb(235, Panel))) gr.FillPath(b, p);
            using (Font f = new Font("Segoe UI Semibold", 10f))
            using (Brush b = new SolidBrush(Text1)) gr.DrawString("WAT IS ER NIEUW", f, b, np.X + 16, np.Y + 14);

            // zijbalk
            gr.FillRectangle(new SolidBrush(Side), 0, 0, SIDE, H);
            using (Font f = new Font("Segoe UI Black", 11f))
            using (Brush b = new SolidBrush(Text1)) gr.DrawString("SMALL GIVEAWAY BIKE", f, b, 18, 12);
            using (Font f = new Font("Segoe UI", 8.5f))
            using (Brush b = new SolidBrush(Text2)) gr.DrawString("BIBLIOTHEEK", f, b, 18, TOP + 30);
            using (Font f = new Font("Segoe UI", 8f))
            using (Brush b = new SolidBrush(Color.FromArgb(90, 96, 110))) gr.DrawString("Updates gaan vanzelf. Opslag blijft bewaard.", f, b, 18, H - 30);

            // bovenbalk (slepen)
            using (Brush b = new SolidBrush(Color.FromArgb(120, 0, 0, 0))) gr.FillRectangle(b, SIDE, 0, W - SIDE, TOP);

            foreach (Btn btn in btns) DrawBtn(gr, btn);
            using (Pen pen = new Pen(Color.FromArgb(60, 255, 255, 255))) gr.DrawRectangle(pen, 0, 0, W - 1, H - 1);
        }

        void DrawBtn(Graphics gr, Btn b)
        {
            bool hov = b == hover && b.Enabled;
            if (b.Kind == 4)   // speltegel in de zijbalk
            {
                Game g = games.Find(x => x.Key == b.Text);
                bool on = g == sel;
                using (GraphicsPath p = Round(b.R, 10))
                {
                    gr.SetClip(p);
                    Cover(gr, g.BgImg, b.R);
                    using (Brush sh = new SolidBrush(Color.FromArgb(on ? 120 : (hov ? 150 : 185), 10, 11, 15))) gr.FillRectangle(sh, b.R);
                    Fit(gr, g.LogoImg, new RectangleF(b.R.X + 12, b.R.Y + 8, b.R.Width - 24, 56));
                    gr.ResetClip();
                    if (on) using (Pen pen = new Pen(Accent, 2.5f)) gr.DrawPath(pen, p);
                }
                string st = g.Busy ? "bezig..." : (g.ExePath() == null ? "niet geïnstalleerd" : (g.HasUpdate() ? "update beschikbaar" : g.Installed()));
                using (Font f = new Font("Segoe UI Semibold", 9f))
                using (Brush br = new SolidBrush(Text1)) gr.DrawString(g.Title, f, br, b.R.X + 12, b.R.Bottom - 40);
                using (Font f = new Font("Segoe UI", 8.5f))
                using (Brush br = new SolidBrush(g.HasUpdate() ? Gold : Text2)) gr.DrawString(st, f, br, b.R.X + 12, b.R.Bottom - 22);
                return;
            }
            if (b.Kind == 3)   // vensterknoppen
            {
                if (hov) using (Brush br = new SolidBrush(b.Text == "✕" ? Color.FromArgb(200, 40, 30) : Color.FromArgb(50, 255, 255, 255))) gr.FillRectangle(br, b.R);
                using (Font f = new Font("Segoe UI", 10f))
                using (Brush br = new SolidBrush(Text1))
                {
                    StringFormat sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
                    gr.DrawString(b.Text, f, br, b.R, sf);
                }
                return;
            }
            Color fill = b.Kind == 0 ? (b.Enabled ? (hov ? Color.FromArgb(244, 96, 66) : Accent) : Color.FromArgb(90, 60, 55))
                       : (hov ? Color.FromArgb(70, 255, 255, 255) : Color.FromArgb(38, 255, 255, 255));
            if (b.Kind == 2 && hov) fill = Color.FromArgb(160, 180, 40, 30);
            using (GraphicsPath p = Round(b.R, b.Kind == 0 ? 10 : 8))
            {
                if (b.Kind == 0 && b.Enabled)   // gloed
                    using (Pen glow = new Pen(Color.FromArgb((int)(40 + 30 * Math.Sin(pulse * 2)), Accent), 6f)) gr.DrawPath(glow, p);
                using (Brush br = new SolidBrush(fill)) gr.FillPath(br, p);
                if (b.Kind == 2) using (Pen pen = new Pen(Color.FromArgb(b.Enabled ? 200 : 60, 230, 80, 60), 1.2f)) gr.DrawPath(pen, p);
            }
            using (Font f = b.Kind == 0 ? new Font("Segoe UI Black", 15f) : new Font("Segoe UI Semibold", 10f))
            using (Brush br = new SolidBrush(b.Enabled ? (b.Kind == 2 ? Color.FromArgb(255, 150, 130) : Color.White) : Color.FromArgb(120, 255, 255, 255)))
            {
                StringFormat sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
                gr.DrawString(b.Text, f, br, b.R, sf);
            }
        }

        // ------------------------------------------------------------------ muis
        Btn Hit(Point p)
        {
            for (int i = btns.Count - 1; i >= 0; i--) if (btns[i].R.Contains(p)) return btns[i];
            return null;
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            if (dragging) { Location = new Point(Location.X + e.X - dragFrom.X, Location.Y + e.Y - dragFrom.Y); return; }
            Btn h = Hit(e.Location);
            if (h != hover) { hover = h; Cursor = h != null && h.Enabled ? Cursors.Hand : Cursors.Default; Invalidate(); }
        }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            Btn h = Hit(e.Location);
            if (h == null && e.Y < TOP) { dragging = true; dragFrom = e.Location; }
        }
        protected override void OnMouseUp(MouseEventArgs e)
        {
            if (dragging) { dragging = false; return; }
            Btn h = Hit(e.Location);
            if (h != null && h.Enabled && h.Click != null) h.Click();
        }
        protected override void OnMouseLeave(EventArgs e) { hover = null; Invalidate(); }
    }

    static class Program
    {
        [STAThread]
        static void Main()
        {
            ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;   // TLS 1.2
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }
}
