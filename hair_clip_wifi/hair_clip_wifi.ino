// Hair clip: upload pictures OR animated GIFs from your phone over WiFi.
// Keep cat_anim.h in the same folder as this file (it holds the waiting-screen cat animation).
// ESP32-C3 Super Mini + ST7735 128x160
// Wiring: SCK->4, SDA->6, CS->7, A0/DC->3, RESET->10, VCC->5V, LED->3.3V, GND->GND
//
// How to use:
//   1. On your phone, join the WiFi network "HairClip" (password: pick-your-own)
//   2. Open a browser and go to http://192.168.4.1
//   3. Pick a photo or a GIF, choose Fit or Fill, tap "Send to clip"
// The picture/animation is saved and comes back after power off.
// Press the BOOT button to turn WiFi off (saves battery) or back on.
//
// The phone does all the GIF decoding and resizing, so no extra libraries are needed.

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "cat_anim.h"           // the cat animation for the waiting screen

#define TFT_SCK   4
#define TFT_MOSI  6
#define TFT_CS    7
#define TFT_DC    3
#define TFT_RST  10
#define BOOT_BTN  9

const char* AP_NAME = "HairClip";
const char* AP_PASS = "pick-your-own";   // change this! at least 8 characters

#define W 128
#define H 160
#define IMG_BYTES (W * H * 2)       // one full-screen frame = 40,960 bytes
#define MAXF 64                     // hard upper limit on frames
#define SHOW_PATH "/show.bin"       // file format: [frame count][delay per frame in ms][frames...]

Adafruit_ST7735 tft = Adafruit_ST7735(&SPI, TFT_CS, TFT_DC, TFT_RST);
WebServer server(80);

File upFile;
size_t upSize = 0, lastShown = 0;
bool wifiOn = false;
unsigned long infoUntil = 0;

File showFile;
uint16_t nFrames = 0, curFrame = 0;
uint16_t delays[MAXF];
bool playing = false;
unsigned long nextFrameAt = 0;

bool waiting = false;              // true while showing the cat "waiting for a picture" screen
uint16_t catStep = 0;
unsigned long nextCatAt = 0;
#define CAT_Y 6

// ---------- The web page your phone opens ----------
const char PAGE[] = R"rawliteral(
<!DOCTYPE html><html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Hair Clip</title>
<style>
*{box-sizing:border-box}
body{margin:0;font-family:-apple-system,system-ui,Segoe UI,Roboto,sans-serif;background:linear-gradient(160deg,#ffe3ef,#e9e4ff);min-height:100vh;color:#333}
.wrap{max-width:400px;margin:0 auto;padding:20px 16px 32px}
h1{font-size:24px;margin:4px 0 2px;text-align:center}
.sub{text-align:center;color:#777;font-size:14px;margin-bottom:16px}
.card{background:#fff;border-radius:20px;padding:18px;box-shadow:0 6px 24px rgba(120,80,160,.15);margin-bottom:14px}
.pick{display:block;border:2px dashed #d7b8ea;border-radius:16px;padding:22px;text-align:center;cursor:pointer;color:#8a4fb5;font-weight:600;font-size:16px}
.pick small{display:block;color:#999;font-weight:400;margin-top:4px;font-size:13px}
.pick.drag{background:#f7efff}
input[type=file]{display:none}
.preview{display:flex;justify-content:center;margin:2px 0 10px}
.clip{background:#2b2b2b;padding:10px;border-radius:18px;box-shadow:0 4px 12px rgba(0,0,0,.25)}
canvas{display:block;width:192px;height:240px;border-radius:4px;image-rendering:pixelated;background:#fff;touch-action:none;cursor:grab}
.tools{display:flex;align-items:center;gap:8px}
.tools button{border:0;background:#f1ecf7;border-radius:10px;padding:8px 12px;font-size:18px;color:#8a4fb5;min-width:44px}
.tools input{flex:1;accent-color:#8a4fb5;min-width:0}
.zv{font-size:13px;color:#8a4fb5;width:40px;text-align:right}
.hint{font-size:12px;color:#aaa;text-align:center;margin-top:8px}
.info{text-align:center;font-size:13px;color:#888;min-height:18px}
.label{font-size:13px;color:#888;margin:14px 0 6px}
.seg{display:flex;background:#f1ecf7;border-radius:12px;padding:4px}
.seg button{flex:1;border:0;background:none;padding:9px;border-radius:9px;font-size:15px;color:#666}
.seg button.on{background:#fff;color:#8a4fb5;font-weight:600;box-shadow:0 1px 4px rgba(0,0,0,.12)}
.send{width:100%;border:0;border-radius:14px;padding:15px;font-size:17px;font-weight:600;color:#fff;background:linear-gradient(90deg,#e05fa0,#8a4fb5);box-shadow:0 6px 16px rgba(170,70,150,.3)}
.send:disabled{opacity:.4;box-shadow:none}
.bar{height:8px;background:#fff;border-radius:4px;overflow:hidden;margin-top:14px;display:none}
.bar div{height:100%;width:0;background:linear-gradient(90deg,#e05fa0,#8a4fb5);transition:width .2s}
.msg{text-align:center;margin-top:10px;font-size:15px;min-height:20px;color:#666}
.ok{color:#2a9d5c;font-weight:600}.err{color:#d33}
</style></head><body><div class="wrap">
<h1>&#10024; Hair Clip</h1>
<div class="sub">Send a photo or GIF to your clip</div>
<div class="card">
  <label class="pick" id="pick">&#128247; Choose a photo or GIF
    <small>Animated GIFs up to <span id="mf">25</span> frames</small>
    <input type="file" id="f" accept="image/*">
  </label>
</div>
<div class="card">
  <div class="preview"><div class="clip"><canvas id="c" width="128" height="160"></canvas></div></div>
  <div class="info" id="info">Your preview will appear here</div>
  <div class="label">Size</div>
  <div class="seg" id="m"><button data-v="fit" class="on">Fit whole picture</button><button data-v="fill">Fill screen</button></div>
  <div class="label">Background</div>
  <div class="seg" id="bg"><button data-v="#ffffff" class="on">White</button><button data-v="#000000">Black</button></div>
  <div class="label">Rotate &amp; resize</div>
  <div class="tools">
    <button id="rl" title="Rotate left">&#8634;</button>
    <button id="rr" title="Rotate right">&#8635;</button>
    <input type="range" id="z" min="30" max="300" value="100">
    <span class="zv" id="zv">100%</span>
  </div>
  <div class="tools" style="margin-top:8px"><button id="rs" style="flex:1;font-size:14px">Reset position</button></div>
  <div class="hint">Drag the preview to move the picture</div>
</div>
<button class="send" id="u" disabled>Send to clip</button>
<div class="bar" id="bar"><div id="fill"></div></div>
<div class="msg" id="s"></div>
</div>
<script>
const $=id=>document.getElementById(id);
const f=$('f'),c=$('c'),x=c.getContext('2d'),u=$('u'),info=$('info'),bar=$('bar'),fillEl=$('fill');
function msg(t,cls){const el=$('s');el.textContent=t;el.className='msg '+(cls||'');}
function seg(id){const el=$(id);el.onclick=e=>{const b=e.target.closest('button');if(!b)return;
  el.querySelectorAll('button').forEach(k=>k.classList.toggle('on',k==b));if(id=='m'){panX=0;panY=0;}build();};
  return ()=>el.querySelector('.on').dataset.v;}
const mode=seg('m'), bgc=seg('bg');
let MAXF=25, src=null, out=[], timer=null;
fetch('/info').then(r=>r.json()).then(j=>{MAXF=j.maxFrames;$('mf').textContent=MAXF;}).catch(()=>{});

// ---- GIF reader (works offline, no internet needed) ----
function parseGIF(buf){
  const b=new Uint8Array(buf); let p=6;
  if(String.fromCharCode(b[0],b[1],b[2])!='GIF') throw 'not a GIF';
  const rd=()=>b[p++], rd16=()=>{const v=b[p]|(b[p+1]<<8);p+=2;return v;};
  const readCT=n=>{const t=[];for(let i=0;i<n;i++){t.push([b[p],b[p+1],b[p+2]]);p+=3;}return t;};
  const GW=rd16(),GH=rd16(),pk=rd(); rd(); rd();
  let gct=null; if(pk&0x80) gct=readCT(1<<((pk&7)+1));
  const frames=[]; let gce={delay:100,trans:-1,disp:0};
  while(p<b.length){
    const t=rd();
    if(t==0x3B) break;
    if(t==0x21){
      const label=rd();
      if(label==0xF9){ rd(); const fl=rd(); const d=rd16(); const ti=rd(); rd();
        gce={delay:d<2?100:d*10, trans:(fl&1)?ti:-1, disp:(fl>>2)&7}; }
      else { let n; while((n=rd())>0) p+=n; }
    } else if(t==0x2C){
      const fx=rd16(),fy=rd16(),fw=rd16(),fh=rd16(),fl=rd();
      let ct=gct; if(fl&0x80) ct=readCT(1<<((fl&7)+1));
      const min=rd(); const parts=[]; let len=0,n;
      while((n=rd())>0){parts.push(b.subarray(p,p+n));len+=n;p+=n;}
      const data=new Uint8Array(len); let o=0; for(const q of parts){data.set(q,o);o+=q.length;}
      frames.push({x:fx,y:fy,w:fw,h:fh,ct,inter:!!(fl&0x40),min,data,...gce});
      gce={delay:100,trans:-1,disp:0};
    } else break;
  }
  if(!frames.length) throw 'no frames found';
  return {W:GW,H:GH,frames};
}
function lzw(min,data,n){
  const out=new Uint8Array(n), clear=1<<min, eoi=clear+1;
  const prefix=new Int16Array(4096), suffix=new Uint8Array(4096), first=new Uint8Array(4096), stack=new Uint8Array(4097);
  for(let i=0;i<clear;i++){prefix[i]=-1;suffix[i]=i;first[i]=i;}
  let size=min+1, mask=(1<<size)-1, next=eoi+1, prev=-1, bits=0, cur=0, dp=0, op=0;
  while(op<n){
    while(bits<size){ if(dp>=data.length) return out; cur|=data[dp++]<<bits; bits+=8; }
    const code=cur&mask; cur>>>=size; bits-=size;
    if(code==clear){ size=min+1; mask=(1<<size)-1; next=eoi+1; prev=-1; continue; }
    if(code==eoi) break;
    if(prev==-1){ out[op++]=suffix[code]; prev=code; continue; }
    let cc=code, sp=0;
    if(code>=next){ stack[sp++]=first[prev]; cc=prev; }
    while(cc>=clear){ stack[sp++]=suffix[cc]; cc=prefix[cc]; }
    stack[sp++]=suffix[cc];
    const fc=suffix[cc];
    while(sp>0&&op<n) out[op++]=stack[--sp];
    if(next<4096){ prefix[next]=prev; suffix[next]=fc; first[next]=first[prev]; next++;
      if(next>mask&&size<12){ size++; mask=(1<<size)-1; } }
    prev=code;
  }
  return out;
}
function rowsOrder(h,inter){
  const a=new Array(h); if(!inter){for(let i=0;i<h;i++)a[i]=i;return a;}
  let i=0; for(const [st,sp] of [[0,8],[4,8],[2,4],[1,2]]) for(let y=st;y<h;y+=sp) a[i++]=y; return a;
}
function paint(scr,fr){
  if(!fr.ct) return;
  const idx=lzw(fr.min,fr.data,fr.w*fr.h), D=scr.data, SW=scr.width, SH=scr.height, rows=rowsOrder(fr.h,fr.inter);
  for(let r=0;r<fr.h;r++){ const yy=fr.y+rows[r]; if(yy>=SH) continue;
    for(let cx=0;cx<fr.w;cx++){ const xx=fr.x+cx; if(xx>=SW) continue;
      const v=idx[r*fr.w+cx]; if(v==fr.trans) continue; const col=fr.ct[v]; if(!col) continue;
      const o=(yy*SW+xx)*4; D[o]=col[0];D[o+1]=col[1];D[o+2]=col[2];D[o+3]=255; } }
}
function clearArea(scr,fr){
  const D=scr.data,SW=scr.width,SH=scr.height;
  for(let y=fr.y;y<Math.min(fr.y+fr.h,SH);y++) for(let xx=fr.x;xx<Math.min(fr.x+fr.w,SW);xx++) D[(y*SW+xx)*4+3]=0;
}

// ---- Fit/fill onto the 128x160 screen ----
let raw=[], totalFrames=1, rot=0, zoom=1, panX=0, panY=0;
function place(source,sw,sh){
  x.fillStyle=bgc(); x.fillRect(0,0,128,160);
  const side=rot%180!=0, ew=side?sh:sw, eh=side?sw:sh;
  const r=(mode()=='fill'?Math.max(128/ew,160/eh):Math.min(128/ew,160/eh))*zoom;
  x.save(); x.translate(64+panX,80+panY); x.rotate(rot*Math.PI/180);
  x.imageSmoothingQuality='high';
  x.drawImage(source,-sw*r/2,-sh*r/2,sw*r,sh*r);
  x.restore();
  return x.getImageData(0,0,128,160);
}
function stop(){ if(timer){clearTimeout(timer);timer=null;} }
function play(i){
  if(!out.length) return; x.putImageData(out[i].data,0,0);
  if(out.length>1) timer=setTimeout(()=>play((i+1)%out.length),Math.max(out[i].delay,20));
}
// Decode the file once into full-size frames
function prepare(){
  raw=[];
  if(src.type=='img'){ raw.push({s:src.img,w:src.img.width,h:src.img.height,delay:0}); totalFrames=1; return; }
  const g=src.gif, n=g.frames.length, step=Math.ceil(n/MAXF);
  const scr=new ImageData(g.W,g.H); let saved=null, acc=0;
  for(let k=0;k<n;k++){
    const fr=g.frames[k];
    if(fr.disp==3) saved=new Uint8ClampedArray(scr.data);
    paint(scr,fr); acc+=fr.delay;
    if(k%step==step-1||k==n-1){
      const cv=document.createElement('canvas'); cv.width=g.W; cv.height=g.H;
      cv.getContext('2d').putImageData(scr,0,0);
      raw.push({s:cv,w:g.W,h:g.H,delay:acc}); acc=0;
    }
    if(fr.disp==2) clearArea(scr,fr); else if(fr.disp==3&&saved) scr.data.set(saved);
  }
  totalFrames=n;
}
// Fit every frame onto the 128x160 screen with the current rotate/zoom/position
function build(){
  if(!raw.length) return; stop();
  out=raw.map(r=>({data:place(r.s,r.w,r.h),delay:r.delay}));
  info.textContent=out.length==1?'Still picture':out.length+' frames'+(totalFrames>out.length?' (shortened from '+totalFrames+')':'');
  u.disabled=false; play(0);
}
let pending=false;
function schedule(){ if(pending) return; pending=true; requestAnimationFrame(()=>{pending=false;build();}); }
const z=$('z'), zv=$('zv');
function resetView(){ rot=0; zoom=1; panX=0; panY=0; z.value=100; zv.textContent='100%'; }
$('rl').onclick=()=>{ rot=(rot+270)%360; build(); };
$('rr').onclick=()=>{ rot=(rot+90)%360; build(); };
$('rs').onclick=()=>{ resetView(); build(); };
z.oninput=()=>{ zoom=z.value/100; zv.textContent=z.value+'%'; schedule(); };
let drag=null;
c.onpointerdown=e=>{ if(!raw.length) return; drag={x:e.clientX,y:e.clientY,px:panX,py:panY}; c.setPointerCapture(e.pointerId); };
c.onpointermove=e=>{ if(!drag) return; const k=128/c.clientWidth;
  panX=drag.px+(e.clientX-drag.x)*k; panY=drag.py+(e.clientY-drag.y)*k; schedule(); };
c.onpointerup=c.onpointercancel=()=>{ drag=null; };
function loadImg(file){return new Promise((res,rej)=>{const i=new Image();i.onload=()=>res(i);i.onerror=()=>rej('unreadable image');i.src=URL.createObjectURL(file);});}

async function handleFile(file){
  if(!file) return;
  msg('Loading...'); u.disabled=true; bar.style.display='none';
  try{
    if(file.type=='image/gif'||file.name.toLowerCase().endsWith('.gif')) src={type:'gif',gif:parseGIF(await file.arrayBuffer())};
    else src={type:'img',img:await loadImg(file)};
    prepare(); resetView(); msg(''); build();
  }catch(e){ msg('Could not read this file: '+e,'err'); }
}
f.onchange=()=>handleFile(f.files[0]);
const pick=$('pick');
pick.ondragover=e=>{e.preventDefault();pick.classList.add('drag');};
pick.ondragleave=()=>pick.classList.remove('drag');
pick.ondrop=e=>{e.preventDefault();pick.classList.remove('drag');handleFile(e.dataTransfer.files[0]);};

u.onclick=()=>{
  stop(); const n=out.length, hdr=new Uint16Array(1+n); hdr[0]=n;
  for(let i=0;i<n;i++) hdr[1+i]=Math.min(out[i].delay,65535);
  const parts=[hdr.buffer];
  for(const o of out){ const d=o.data.data, p=new Uint16Array(128*160);
    for(let i=0,j=0;i<d.length;i+=4,j++) p[j]=((d[i]&0xF8)<<8)|((d[i+1]&0xFC)<<3)|(d[i+2]>>3);
    parts.push(p.buffer); }
  const fd=new FormData(); fd.append('img',new Blob(parts),'show.bin');
  const xhr=new XMLHttpRequest(); xhr.open('POST','/upload');
  xhr.upload.onprogress=e=>{ if(!e.lengthComputable) return; const p=Math.round(e.loaded*100/e.total);
    fillEl.style.width=p+'%'; msg(p<100?'Sending... '+p+'%':'Saving on clip...'); };
  xhr.onload=()=>{ if(xhr.status==200){fillEl.style.width='100%';msg('Done! Check your clip \u2728','ok');}
    else msg('Error: '+xhr.responseText,'err'); u.disabled=false; play(0); };
  xhr.onerror=()=>{ msg('Could not reach the clip. Is your phone still on HairClip WiFi?','err'); u.disabled=false; play(0); };
  u.disabled=true; bar.style.display='block'; fillEl.style.width='0%'; msg('Sending... 0%'); xhr.send(fd);
};
</script></body></html>
)rawliteral";

// ---------- Screen helpers ----------
void status(const char* msg, long num = -1) {
  tft.fillRect(0, 122, W, 38, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 128); tft.print(msg);
  if (num >= 0) { tft.setCursor(4, 142); tft.print(num / 1024); tft.print(" KB"); }
  Serial.print(msg); if (num >= 0) { Serial.print(" "); Serial.print(num); } Serial.println();
}

void showInfo() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_MAGENTA);
  tft.setCursor(4, 6);   tft.print("Hair Clip");
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 26);  tft.print("WiFi is ON");
  tft.setCursor(4, 42);  tft.print("Join WiFi:");
  tft.setCursor(4, 54);  tft.print(AP_NAME);
  tft.setCursor(4, 70);  tft.print("Password:");
  tft.setCursor(4, 82);  tft.print(AP_PASS);
  tft.setCursor(4, 98);  tft.print("Then open:");
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(4, 110); tft.print("192.168.4.1");
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 134); tft.print("BOOT button:");
  tft.setCursor(4, 146); tft.print("WiFi on/off");
}

void centerText(const char* t, int y) {
  tft.setCursor((W - (int)strlen(t) * 6) / 2, y);
  tft.print(t);
}

// Cat animation + instructions, shown when there's no saved picture yet
void startWaiting() {
  waiting = true; playing = false;
  tft.fillScreen(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setTextColor(0x8A56);                      // purple
  centerText("Waiting for a picture", 126);
  if (wifiOn) {
    tft.setTextColor(0x2589);                    // green
    centerText("WiFi: ON", 142);
  } else {
    tft.setTextColor(0xD8A7);                    // red
    centerText("WiFi: OFF", 142);
  }
  catStep = 0; nextCatAt = millis();
}

void drawCatFrame(uint8_t u) {
  tft.startWrite();
  tft.setAddrWindow(0, CAT_Y, CAT_W, CAT_H);
  for (uint32_t i = CAT_OFFSETS[u]; i < CAT_OFFSETS[u + 1]; i++) {
    uint16_t e = CAT_DATA[i];
    tft.writeColor(CAT_PALETTE[e >> 11], e & 0x7FF);   // colour, how many pixels
  }
  tft.endWrite();
}

// ---------- Saved picture / animation ----------
int maxFrames() {
  long n = ((long)LittleFS.totalBytes() - 65536) / (IMG_BYTES + 2);
  if (n < 1) n = 1;
  if (n > MAXF) n = MAXF;
  return n;
}

bool loadShow() {
  if (showFile) showFile.close();
  playing = false; nFrames = 0;
  showFile = LittleFS.open(SHOW_PATH, "r");
  if (!showFile) return false;
  uint16_t n = 0;
  if (showFile.read((uint8_t*)&n, 2) != 2 || n == 0 || n > MAXF ||
      showFile.size() != 2 + 2 * (size_t)n + (size_t)n * IMG_BYTES) {
    showFile.close();
    return false;
  }
  showFile.read((uint8_t*)delays, 2 * n);
  nFrames = n; curFrame = 0; nextFrameAt = millis(); playing = true;
  return true;
}

void drawFrame(uint16_t i) {
  static uint16_t buf[W * 8];                       // 8 rows at a time
  showFile.seek(2 + 2 * (size_t)nFrames + (size_t)i * IMG_BYTES);
  tft.startWrite();
  tft.setAddrWindow(0, 0, W, H);
  for (int y = 0; y < H; y += 8) {
    showFile.read((uint8_t*)buf, sizeof(buf));
    tft.writePixels(buf, W * 8);
  }
  tft.endWrite();
}

void resumeShow() {
  if (nFrames && showFile) { waiting = false; playing = true; curFrame = 0; nextFrameAt = millis(); }
  else startWaiting();
}

// ---------- Upload handling ----------
void handleUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    infoUntil = 0; playing = false; waiting = false; nFrames = 0;
    if (showFile) showFile.close();
    LittleFS.remove(SHOW_PATH);                     // make room for the new one
    upFile = LittleFS.open(SHOW_PATH, "w");
    upSize = 0; lastShown = 0;
    status(upFile ? "Receiving..." : "ERROR: can't save");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upFile) {
      upFile.write(up.buf, up.currentSize);
      upSize += up.currentSize;
      if (upSize - lastShown >= 32768) { lastShown = upSize; status("Receiving...", upSize); }
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upFile) upFile.close();
    status("Received", upSize);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
    status("Upload stopped", upSize);
  }
}

void handleUploadDone() {
  if (loadShow()) {
    server.send(200, "text/plain", "OK");
  } else {
    LittleFS.remove(SHOW_PATH);
    startWaiting();
    status("Upload failed", upSize);
    server.send(400, "text/plain", "Upload incomplete or too big");
  }
}

// ---------- WiFi on/off ----------
void startWifi() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_NAME, AP_PASS);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // lower power: more stable on the Super Mini and saves battery
  server.begin();
  wifiOn = true;
  playing = false;
  waiting = false;
  showInfo();
  infoUntil = millis() + 6000;          // show the info screen for 6 seconds
}

void stopWifi() {
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiOn = false;
  infoUntil = 0;
  resumeShow();
}

void setup() {
  Serial.begin(115200);
  pinMode(BOOT_BTN, INPUT_PULLUP);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);   // same setting that worked before
  tft.setRotation(0);

  bool fsOk = LittleFS.begin(true);   // formats the storage the first time

  // Troubleshooting: show why the board started and whether storage works
  esp_reset_reason_t why = esp_reset_reason();
  const char* whyText = why == ESP_RST_POWERON  ? "power on" :
                        why == ESP_RST_BROWNOUT ? "LOW POWER (brownout)" :
                        why == ESP_RST_PANIC    ? "CRASH" :
                        why == ESP_RST_SW       ? "software reset" :
                        why == ESP_RST_EXT      ? "RST button" : "other";
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 40);  tft.print("Started by:");
  tft.setCursor(4, 54);  tft.print(whyText);
  tft.setCursor(4, 80);  tft.print("Storage: "); tft.print(fsOk ? "OK" : "FAILED");
  Serial.printf("Start reason: %s, storage %s\n", whyText, fsOk ? "OK" : "FAILED");
  delay(3000);

  LittleFS.remove("/img.bin");   // leftovers from the previous version
  LittleFS.remove("/tmp.bin");
  loadShow();

  server.on("/", HTTP_GET, []() { server.send(200, "text/html; charset=utf-8", PAGE); });
  server.on("/info", HTTP_GET, []() {
    server.send(200, "application/json", String("{\"maxFrames\":") + maxFrames() + "}");
  });
  server.on("/upload", HTTP_POST, handleUploadDone, handleUpload);

  startWifi();
}

void loop() {
  if (wifiOn) server.handleClient();

  // After the info screen, go back to the saved picture/animation
  if (infoUntil && millis() > infoUntil) {
    infoUntil = 0;
    resumeShow();
  }

  // Play the next frame when it's time
  if (playing && !infoUntil && (long)(millis() - nextFrameAt) >= 0) {
    drawFrame(curFrame);
    if (nFrames == 1) {
      playing = false;                              // still picture: draw once
    } else {
      nextFrameAt = millis() + max((uint16_t)20, delays[curFrame]);
      curFrame = (curFrame + 1) % nFrames;
    }
  }

  // Waiting screen: next cat frame
  if (waiting && !infoUntil && (long)(millis() - nextCatAt) >= 0) {
    drawCatFrame(CAT_SEQUENCE[catStep]);
    catStep = (catStep + 1) % CAT_STEPS;
    nextCatAt = millis() + CAT_DELAY_MS;
  }

  // BOOT button toggles WiFi
  static bool lastBtn = HIGH;
  bool btn = digitalRead(BOOT_BTN);
  if (lastBtn == HIGH && btn == LOW) {
    delay(30);
    if (digitalRead(BOOT_BTN) == LOW) {
      if (wifiOn) stopWifi();
      else startWifi();
    }
  }
  lastBtn = btn;
}
