/**
 * @file wifi_page.h
 * @brief 配网网页（纯静态 HTML/CSS/JS，PROGMEM 存于 Flash，与业务逻辑分离）
 * @details
 *   本文件把配网页面代码从业务逻辑中分离出来，改页面只需动这个文件；页面以 PROGMEM 存于 Flash
 *   （不占 RAM），发送时用 server.send_P 从 Flash 直接读取。
 *
 *   页面交互约定（与 wifi.cpp 接口对应）：GET / 返回本页面；GET /scan 返回扫描结果 JSON
 *   [{"ssid","rssi","enc"}, ...]；GET /saved 返回已保存列表；POST /save 带 ssid/pass 参数，
 *   保存后自动重启；POST /delete 删除一组已保存 WiFi；其它地址被 DNS 劫持 + 302 重定向到 /
 *   （配合手机强制门户自动弹窗）。
 *
 *   移植说明：原 ESP_MCP23017 页面含 MQTT 服务器与通道控制（/control、/ctrl、/ctrl_status），
 *   本工程无对应业务模块，故只保留 WiFi 配网部分；扫描/选择/保存/自动弹页的交互与原件一致。
 */

#ifndef __WIFI_PAGE_H__
#define __WIFI_PAGE_H__

#include "blink_config.h"

const char WIFI_PAGE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP配网</title>
<style>
body{font-family:sans-serif;max-width:480px;margin:24px auto;padding:0 16px;overscroll-behavior-y:contain;}  /* 防止整页下拉刷新 */
input,button{width:100%;padding:10px;margin:6px 0;box-sizing:border-box;font-size:16px;}
button{background:#007aff;color:#fff;border:none;border-radius:6px;}
.ap{background:#f2f2f2;color:#333;text-align:left;}
#msg{color:#0a0;margin-top:12px;}
#list{max-height:255px;overflow-y:auto;overscroll-behavior:contain;-webkit-overflow-scrolling:touch;}  /* 每项约51px，最多显示5个，超出滚动；滚到边缘不联动整页（防误触发下拉刷新） */
#saved{max-height:180px;overflow-y:auto;}
.row{display:flex;align-items:center;justify-content:space-between;background:#f2f2f2;border-radius:6px;padding:8px 10px;margin:6px 0;}
.row span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap;}
.row button{width:auto;margin:0 0 0 8px;padding:6px 12px;background:#ff3b30;}
</style>
</head>
<body>
<h2>ESP 配网</h2>
<h3>要连接的 WiFi</h3>
<input id="ssid" placeholder="WiFi 名称">
<input id="pass" type="password" placeholder="WiFi 密码（开放网络留空）">
<button onclick="save()">保存并重启</button>
<div id="msg"></div>
<h3>已保存的 WiFi（最多 5 个）</h3>
<div id="saved">加载中...</div>
<h3>附近的 WiFi</h3>
<button onclick="scan()">扫描周围 WiFi</button>
<div id="list">点击上方按钮开始扫描...</div>
<script>
function scan(){
  var list=document.getElementById('list');
  list.textContent='扫描中，请稍候...';
  function poll(){
    fetch('/scan').then(function(r){return r.json();}).then(function(d){
      if(d && d.error){ list.textContent='扫描失败，请重试'; return; }
      if(d && d.scanning){ setTimeout(poll, 500); return; }
      var aps=(d && d.aps) ? d.aps : [];
      list.textContent='';
      if(!aps.length){ list.textContent='未扫描到 WiFi'; return; }
      aps.forEach(function(a){
        // 用 DOM + textContent 渲染，避免恶意 SSID 被当作 HTML 执行
        var b=document.createElement('button');
        b.className='ap';
        b.textContent=a.ssid+'  ['+a.rssi+']'+(a.enc?' [加密]':'');
        b.onclick=function(){ pick(a.ssid); };
        list.appendChild(b);
      });
    }).catch(function(){ list.textContent='扫描失败，请重试'; });
  }
  poll();
}
function pick(s){document.getElementById('ssid').value=s;}
function loadSaved(){
  var box=document.getElementById('saved');
  fetch('/saved').then(function(r){return r.json();}).then(function(d){
    var aps=(d && d.aps) ? d.aps : [];
    box.textContent='';
    if(!aps.length){ box.textContent='暂无已保存的 WiFi'; return; }
    aps.forEach(function(a){
      var row=document.createElement('div');
      row.className='row';
      var name=document.createElement('span');
      name.textContent=a.ssid;
      var del=document.createElement('button');
      del.textContent='删除';
      del.onclick=function(){ delSaved(a.ssid); };
      row.appendChild(name);
      row.appendChild(del);
      box.appendChild(row);
    });
  }).catch(function(){ box.textContent='读取失败，请刷新重试'; });
}
function delSaved(s){
  if(!confirm('删除 '+s+' ？')) return;
  fetch('/delete',{
    method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'ssid='+encodeURIComponent(s)
  }).then(function(r){return r.text();})
    .then(function(t){
      document.getElementById('msg').textContent=t;
      loadSaved();
    });
}
function save(){
  var s=document.getElementById('ssid').value;
  var p=document.getElementById('pass').value;
  if(!s){document.getElementById('msg').textContent='请输入 WiFi 名称';return;}
  document.getElementById('msg').textContent='保存中...';
  fetch('/save',{
    method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent(p)
  }).then(function(r){return r.text();})
    .then(function(t){document.getElementById('msg').textContent=t;});
}
loadSaved();
</script>
</body>
</html>
)rawliteral";

#endif //__WIFI_PAGE_H__
