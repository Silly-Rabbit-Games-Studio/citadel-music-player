using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Net;
using System.Net.Http;
using System.Diagnostics;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Reflection;
using System.Windows.Forms;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

[assembly: AssemblyTitle("Silly Rabbit Music Player Lite")]
[assembly: AssemblyProduct("Silly Rabbit Music Player Lite")]
[assembly: AssemblyCompany("GameForge Collective Studios")]
[assembly: AssemblyCopyright("Copyright (c) 2026 GameForge Collective Studios")]
[assembly: AssemblyVersion("2.0.0.0")]
[assembly: AssemblyFileVersion("2.0.0.0")]

namespace CTCPlayerEdgeEdition {
 static class Program { [STAThread] static void Main(){Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);Application.Run(new PlayerForm());} }
 public sealed class PlayerForm:Form {
  new const string ProductName="Silly Rabbit Music Player Lite";
  const string CurrentVersion="2.0.0";
  // Same data folder as the 1.1 release (then called Citadel Music Player Lite), so website sign-ins and settings carry over. Builds in
  // between used the misspelled SillyRabbitGamesStudio\StillyRabbitStudiosMusicPlayerLite folder;
  // keep using that one if it is the only one that exists.
  static readonly string DataFolder=ResolveDataFolder();
  static string ResolveDataFolder(){string root=Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);string current=Path.Combine(root,"GameForgeCollective","CitadelMusicPlayerLite");string interim=Path.Combine(root,"SillyRabbitGamesStudio","StillyRabbitStudiosMusicPlayerLite");return !Directory.Exists(current)&&Directory.Exists(interim)?interim:current;}
  const string ReleaseApi="https://api.github.com/repos/Silly-Rabbit-Games-Studio/silly-rabbit-music-player/releases/latest";
  readonly WebView2 web=new WebView2(); readonly Panel side=new Panel(); readonly ComboBox services=new ComboBox(); readonly TextBox address=new TextBox(); readonly Label title=new Label(); readonly Label artist=new Label(); readonly ListBox playlist=new ListBox(); readonly TrackBar volume=new TrackBar(); readonly List<string> localFiles=new List<string>(); readonly FlowLayoutPanel buttonGrid=new FlowLayoutPanel(); readonly CheckBox gpuToggle=new CheckBox();
  int localIndex=-1; bool compact; bool serviceChangeEnabled; bool shuffle; bool repeat; readonly Random random=new Random();
  public PlayerForm(){Text=ProductName;BackColor=Color.FromArgb(14,21,31);ForeColor=Color.White;Width=1180;Height=780;MinimumSize=new Size(760,520);
   side.Dock=DockStyle.Right;side.Width=330;side.Padding=new Padding(12);side.AutoScroll=true;side.BackColor=Color.FromArgb(24,34,48);web.Dock=DockStyle.Fill;Controls.Add(web);Controls.Add(side);
   var brand=new Label{Text="SILLY RABBIT MUSIC PLAYER LITE\r\nGAMEFORGE COLLECTIVE STUDIOS",ForeColor=Color.FromArgb(240,181,76),Font=new Font("Segoe UI",10,FontStyle.Bold),Dock=DockStyle.Top,Height=56};
   var display=new Panel{Dock=DockStyle.Top,Height=78,BackColor=Color.FromArgb(2,7,6),Padding=new Padding(8)};title.Text="Music websites and local library";title.ForeColor=Color.FromArgb(84,213,217);title.Font=new Font("Consolas",10,FontStyle.Bold);title.Dock=DockStyle.Top;title.Height=27;artist.Text="Microsoft Edge WebView2 edition";artist.ForeColor=Color.FromArgb(142,182,168);artist.Dock=DockStyle.Top;artist.Height=35;display.Controls.Add(artist);display.Controls.Add(title);
   services.DropDownStyle=ComboBoxStyle.DropDownList;services.Dock=DockStyle.Top;services.Height=32;services.Items.AddRange(new object[]{"YouTube Music","YouTube","Spotify","Apple Music","TIDAL","Twitch","Kick","SoundCloud","Bandcamp","Mixcloud","Netflix","Disney+","Max (HBO)","Hulu","Prime Video","Peacock","Paramount+","ESPN+","Crunchyroll"});services.SelectedIndex=0;
   address.Text="https://music.youtube.com";address.Dock=DockStyle.Top;address.Height=30;
   buttonGrid.Dock=DockStyle.Top;buttonGrid.Height=198;buttonGrid.Padding=new Padding(0,5,0,0);buttonGrid.WrapContents=true;buttonGrid.BackColor=side.BackColor;
   AddGrid("BACK",delegate{if(web.CanGoBack)web.GoBack();});AddGrid("PLAY",delegate{Site("play");});AddGrid("PAUSE",delegate{Site("pause");});AddGrid("PREVIOUS",PreviousTrack);AddGrid("NEXT / SKIP",NextTrack);AddGrid("-10 SEC",delegate{Seek(-10);});AddGrid("+10 SEC",delegate{Seek(10);});AddGrid("SHUFFLE",ToggleShuffle);AddGrid("REPEAT",ToggleRepeat);AddGrid("LIST",delegate{playlist.Visible=!playlist.Visible;});AddGrid("MINI",ToggleMini);AddGrid("BOSS MODE",delegate{TopMost=!TopMost;});
   var go=MakeWide("GO",delegate{Navigate(address.Text);});var update=MakeWide("CHECK FOR UPDATES",CheckForUpdates);gpuToggle.Text="Use hardware acceleration (restart)";gpuToggle.Checked=LoadGpuSetting();gpuToggle.ForeColor=Color.White;gpuToggle.BackColor=side.BackColor;gpuToggle.Dock=DockStyle.Top;gpuToggle.Height=30;gpuToggle.CheckedChanged+=delegate{SaveGpuSetting(gpuToggle.Checked);};playlist.Dock=DockStyle.Top;playlist.Height=145;playlist.BackColor=Color.FromArgb(4,9,14);playlist.ForeColor=Color.FromArgb(120,211,214);playlist.BorderStyle=BorderStyle.FixedSingle;playlist.DoubleClick+=delegate{if(playlist.SelectedIndex>=0)PlayLocal(playlist.SelectedIndex);};
   var addLocal=MakeWide("ADD LOCAL MUSIC",ChooseLocal);volume.Dock=DockStyle.Top;volume.Height=35;volume.Minimum=0;volume.Maximum=100;volume.Value=80;volume.TickStyle=TickStyle.None;volume.Scroll+=delegate{Site("volume",(volume.Value/100.0).ToString(System.Globalization.CultureInfo.InvariantCulture));};
   side.Controls.Add(volume);side.Controls.Add(addLocal);side.Controls.Add(playlist);side.Controls.Add(gpuToggle);side.Controls.Add(update);side.Controls.Add(buttonGrid);side.Controls.Add(go);side.Controls.Add(address);side.Controls.Add(services);side.Controls.Add(display);side.Controls.Add(brand);
   services.SelectedIndexChanged+=delegate{if(!serviceChangeEnabled)return;address.Text=ServiceUrl(services.SelectedItem.ToString());Navigate(address.Text);};address.KeyDown+=delegate(object s,KeyEventArgs e){if(e.KeyCode==Keys.Enter){Navigate(address.Text);e.SuppressKeyPress=true;}};Shown+=async delegate{await InitializeAsync();};
  }
  void AddGrid(string text,EventHandler handler){var b=new Button{Text=text,Width=text=="BOSS MODE"?94:93,Height=34,Margin=new Padding(2),FlatStyle=FlatStyle.Flat,BackColor=Color.FromArgb(48,62,82),ForeColor=Color.White};b.Click+=handler;buttonGrid.Controls.Add(b);}
  Button MakeWide(string text,EventHandler handler){var b=new Button{Text=text,Dock=DockStyle.Top,Height=38,FlatStyle=FlatStyle.Flat,BackColor=Color.FromArgb(48,62,82),ForeColor=Color.White};b.Click+=handler;return b;}
  async Task InitializeAsync(){try{string profile=Path.Combine(DataFolder,"Profile");// Keep audio out of a separate audio-service process so Discord "stream with sound" and OBS
   // Application Audio Capture can pick up the player.
   var options=new CoreWebView2EnvironmentOptions("--disable-features=AudioServiceOutOfProcess"+(gpuToggle.Checked?"":" --disable-gpu --disable-gpu-compositing"));var env=await CoreWebView2Environment.CreateAsync(null,profile,options);await web.EnsureCoreWebView2Async(env);web.BackColor=Color.Black;web.CoreWebView2.Settings.AreDefaultContextMenusEnabled=true;web.CoreWebView2.Settings.AreDevToolsEnabled=false;web.CoreWebView2.WebMessageReceived+=delegate(object sender,CoreWebView2WebMessageReceivedEventArgs args){if(args.TryGetWebMessageAsString()=="ctc-ended"&&!repeat&&PlayingLocal())NextTrack(null,EventArgs.Empty);};web.CoreWebView2.NewWindowRequested+=delegate(object s,CoreWebView2NewWindowRequestedEventArgs e){e.Handled=true;Navigate(e.Uri);};web.CoreWebView2.NavigationCompleted+=delegate(object sender,CoreWebView2NavigationCompletedEventArgs e){if(!e.IsSuccess){title.Text="Page could not be loaded";artist.Text="Check your connection or try GO again";return;}if(web.Source!=null){address.Text=web.Source.ToString();SyncService(address.Text);}title.Text=String.IsNullOrWhiteSpace(web.CoreWebView2.DocumentTitle)?"Website":web.CoreWebView2.DocumentTitle;artist.Text=address.Text;Script("(()=>{const m=document.querySelector('video,audio');if(m&&!m.dataset.ctc){m.dataset.ctc='1';m.loop="+(repeat?"true":"false")+";m.addEventListener('ended',()=>chrome.webview.postMessage('ctc-ended'))}})()");};serviceChangeEnabled=true;Navigate(address.Text);}catch(Exception ex){MessageBox.Show("WebView2 could not start: "+ex.Message,Text,MessageBoxButtons.OK,MessageBoxIcon.Error);}}
  string GpuSettingPath(){return Path.Combine(DataFolder,"gpu.txt");}
  bool LoadGpuSetting(){try{return File.ReadAllText(GpuSettingPath())!="off";}catch{return true;}}
  void SaveGpuSetting(bool enabled){try{string p=GpuSettingPath();Directory.CreateDirectory(Path.GetDirectoryName(p));File.WriteAllText(p,enabled?"on":"off");}catch{}}
  void SyncService(string url){string host="";try{host=new Uri(url).Host.ToLowerInvariant();}catch{return;}for(int i=0;i<services.Items.Count;i++){string item=services.Items[i].ToString();try{if(host.EndsWith(new Uri(ServiceUrl(item)).Host,StringComparison.OrdinalIgnoreCase)){serviceChangeEnabled=false;services.SelectedIndex=i;serviceChangeEnabled=true;return;}}catch{}}}
  void ChooseLocal(object s,EventArgs e){using(var d=new OpenFileDialog{Multiselect=true,Filter="Media files|*.mp3;*.wav;*.ogg;*.m4a;*.aac;*.flac;*.opus;*.webm;*.mp4;*.mkv;*.mov;*.avi|Audio files|*.mp3;*.wav;*.ogg;*.m4a;*.aac;*.flac;*.opus|Video files|*.mp4;*.mkv;*.mov;*.avi;*.webm|All files|*.*"})if(d.ShowDialog(this)==DialogResult.OK){foreach(string f in d.FileNames)if(!localFiles.Contains(f)){localFiles.Add(f);playlist.Items.Add(Path.GetFileName(f));}playlist.Visible=true;if(localIndex<0&&localFiles.Count>0)PlayLocal(0);}}
  void PlayLocal(int index){if(web.CoreWebView2==null||localFiles.Count==0)return;localIndex=(index+localFiles.Count)%localFiles.Count;playlist.SelectedIndex=localIndex;string file=localFiles[localIndex];title.Text=Path.GetFileNameWithoutExtension(file);artist.Text="Local library";web.CoreWebView2.Navigate(new Uri(file).AbsoluteUri);}
  void PreviousTrack(object s,EventArgs e){if(PlayingLocal())PlayLocal(localIndex-1);else Site("skip","'previous'");}
  void Seek(int seconds){Site("seek",seconds.ToString());}
  void ToggleShuffle(object s,EventArgs e){shuffle=!shuffle;((Button)s).Text=shuffle?"SHUFFLE ON":"SHUFFLE";}
  void ToggleRepeat(object s,EventArgs e){repeat=!repeat;((Button)s).Text=repeat?"REPEAT ON":"REPEAT";Site("loop",repeat?"true":"false");}
  int NextRandomIndex(){int next;do{next=random.Next(localFiles.Count);}while(localFiles.Count>1&&next==localIndex);return next;}
  void NextTrack(object s,EventArgs e){if(PlayingLocal())PlayLocal(shuffle&&localFiles.Count>1?NextRandomIndex():localIndex+1);else Site("skip","\'next\'");}
  void Navigate(string value){if(web.CoreWebView2==null)return;Uri u;if(!Uri.TryCreate(value,UriKind.Absolute,out u))Uri.TryCreate("https://www.google.com/search?q="+Uri.EscapeDataString(value),UriKind.Absolute,out u);if(u!=null&&(u.Scheme=="https"||u.Scheme=="http"||u.Scheme=="file"))web.CoreWebView2.Navigate(u.ToString());}
  async void CheckForUpdates(object s,EventArgs e){try{using(var client=new HttpClient()){client.DefaultRequestHeaders.UserAgent.ParseAdd("Silly-Rabbit-Music-Player-Lite/"+CurrentVersion);client.Timeout=TimeSpan.FromSeconds(8);string json=await client.GetStringAsync(ReleaseApi);Match tag=Regex.Match(json,"\\\"tag_name\\\"\\s*:\\s*\\\"([^\\\"]+)\\\"");Match url=Regex.Match(json,"\\\"html_url\\\"\\s*:\\s*\\\"([^\\\"]+)\\\"");if(!tag.Success){MessageBox.Show("No published update is available yet.",ProductName,MessageBoxButtons.OK,MessageBoxIcon.Information);return;}if(!IsNewer(tag.Groups[1].Value,CurrentVersion)){MessageBox.Show("You have the latest version ("+CurrentVersion+").",ProductName,MessageBoxButtons.OK,MessageBoxIcon.Information);return;}if(MessageBox.Show("Version "+tag.Groups[1].Value+" is available (you have "+CurrentVersion+"). Open the download page?",ProductName,MessageBoxButtons.YesNo,MessageBoxIcon.Information)==DialogResult.Yes)Process.Start(new ProcessStartInfo{FileName=(url.Success?url.Groups[1].Value:"https://github.com/Silly-Rabbit-Games-Studio/silly-rabbit-music-player/releases"),UseShellExecute=true});}}catch(Exception ex){MessageBox.Show("Update check could not connect. You can check the GitHub release page manually.\r\n\r\n"+ex.Message,ProductName,MessageBoxButtons.OK,MessageBoxIcon.Warning);}}
  static bool IsNewer(string tag,string current){Version a,b;Match m=Regex.Match(tag??"","\\d+(\\.\\d+){1,3}");if(!m.Success||!Version.TryParse(m.Value,out a)||!Version.TryParse(current,out b))return true;return a>b;}
  // Website controls shared with the full edition (full/src/shared/site-controls.js, embedded at build time).
  static readonly string SiteControls=LoadSiteControls();
  static string LoadSiteControls(){using(Stream st=Assembly.GetExecutingAssembly().GetManifestResourceStream("SiteControls.js")){if(st==null)return "";using(var r=new StreamReader(st))return r.ReadToEnd();}}
  new void Site(string command,params string[] args){Script(SiteControls+"\n;window.__citadelSite&&window.__citadelSite."+command+"("+String.Join(",",args)+")");}
  bool PlayingLocal(){return localFiles.Count>0&&localIndex>=0&&web.Source!=null&&web.Source.IsFile;}
  async void Script(string script){if(web.CoreWebView2!=null)try{await web.CoreWebView2.ExecuteScriptAsync(script);}catch{}}
  void ToggleMini(object s,EventArgs e){compact=!compact;if(compact){Width=680;Height=520;side.Width=310;TopMost=true;playlist.Height=80;}else{Width=1180;Height=780;side.Width=330;TopMost=false;playlist.Height=145;}}
  string ServiceUrl(string n){switch(n){case"YouTube":return"https://www.youtube.com";case"Spotify":return"https://open.spotify.com";case"Apple Music":return"https://music.apple.com";case"TIDAL":return"https://listen.tidal.com";case"Twitch":return"https://www.twitch.tv";case"Kick":return"https://kick.com";case"SoundCloud":return"https://soundcloud.com";case"Bandcamp":return"https://bandcamp.com";case"Mixcloud":return"https://www.mixcloud.com";case"Netflix":return"https://www.netflix.com";case"Disney+":return"https://www.disneyplus.com";case"Max (HBO)":return"https://www.max.com";case"Hulu":return"https://www.hulu.com";case"Prime Video":return"https://www.primevideo.com";case"Peacock":return"https://www.peacocktv.com";case"Paramount+":return"https://www.paramountplus.com";case"ESPN+":return"https://plus.espn.com";case"Crunchyroll":return"https://www.crunchyroll.com";default:return"https://music.youtube.com";}}
 }
}


