#pragma once

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Universal IR Hub</title>

<style>
body{
    background:#0f172a;
    color:#fff;
    font-family:system-ui,sans-serif;
    margin:0 auto;
    padding:16px;
    max-width:480px;
}

.card{
    background:#1e293b;
    border-radius:16px;
    padding:16px;
    margin-bottom:12px;
}

h1,h2,h3{
    margin-top:0;
}

button{
    width:100%;
    min-height:56px;
    margin-top:8px;
    border:none;
    border-radius:12px;
    background:#2563eb;
    color:#fff;
    font-size:16px;
}

input,select{
    width:100%;
    box-sizing:border-box;
    padding:12px;
    margin-top:8px;
    border:none;
    border-radius:12px;
}

.device-grid{
    display:grid;
    gap:10px;
}

.device-card{
    background:#334155;
    border-radius:12px;
    padding:18px;
    text-align:center;
    font-size:20px;
    cursor:pointer;
}


.dpad{
    display:grid;
    grid-template-columns:1fr 1fr 1fr;
    gap:8px;
}

#toast{
    display:none;
    position:fixed;
    left:16px;
    right:16px;
    bottom:16px;
    background:#16a34a;
    padding:12px;
    border-radius:12px;
    text-align:center;
}

.remote-grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;}
.remote-item{touch-action:none;}
.dragging{opacity:.5;}


.device-admin-row{
display:flex;
justify-content:space-between;
align-items:center;
gap:10px;
margin:8px 0;
}
.device-admin-row span{
flex:1;
}
.delete-btn{
width:auto;
min-width:60px;
background:#dc2626;
}

</style>
</head>
<body>

<div id="toast"></div>

<h1>Universal IR Hub</h1>

<div id="dashboardView">
    <div class="card">
        <h3>Devices</h3>
        <div id="deviceGrid" class="device-grid"></div>
    </div>
</div>

<div id="remoteView" style="display:none">
    <div class="card">
        <button onclick="showDashboard()">Devices</button>
        <h2 id="currentDevice"></h2>
    </div>

    <div class="card">
        <div id="remoteButtons" class="remote-grid"></div>
    </div>
</div>

<div class="card">
<details>
<summary>Admin</summary>

<h3>Status</h3>
<div id="status">Loading...</div>
<button onclick="refreshStatus()">Refresh Status</button>

<h3>Device Manager</h3>
<input id="deviceName" placeholder="Device Name">
<select id="deviceEmitter">
<option value="TX1">TX1</option>
<option value="TX2">TX2</option>
<option value="BOTH">BOTH</option>
</select>
<button onclick="addDevice()">Add Device</button>
<div id="deviceAdminList"></div>
<button style="background:#dc2626" onclick="removeDevice()">Remove Device</button>

<h3>IR Learning</h3>
<button onclick="startLearning()">Start Learning</button>
<button onclick="getLearned()">Show Last Learned Code</button>
<div id="learnResult"></div>

<h3>Command Storage</h3>

<h3>Remote Layout</h3>
<div id="layoutCommands"></div>
<button onclick="saveSelectedLayout()">Save Layout</button>
<select id="cmdDevice"></select>
<select id="savedCommands"></select>
<input id="cmdName" placeholder="New Command Name">
<button onclick="saveCommand()">Save Learned Command</button>
<button onclick="sendCommand()">Send Command</button>
<button onclick="deleteCommand()">Delete Command</button>
<div id="cmdResult"></div>

<h3>Pass Through</h3>
<button onclick="enablePass()">Enable</button>
<button onclick="disablePass()">Disable</button>

<h3>System</h3>
<button onclick="rebootESP()">Reboot ESP32</button>

</details>
</div>

<script>
let selectedDevice=null;
let editMode=false;
let currentCommands=[];
let draggedCommand=null;

function toast(msg){
    const t=document.getElementById('toast');
    t.innerText=msg;
    t.style.display='block';
    setTimeout(()=>t.style.display='none',1500);
}

function iconFor(name){ return ''; }

function showDashboard(){
    document.getElementById('dashboardView').style.display='block';
    document.getElementById('remoteView').style.display='none';
}

function selectDevice(device){
    selectedDevice=device;
    document.getElementById('currentDevice').innerText=device;
    document.getElementById('dashboardView').style.display='none';
    document.getElementById('remoteView').style.display='block';
    document.getElementById('cmdDevice').value=device;
    loadCommands();
}

function refreshStatus(){fetch('/api/status').then(r=>r.json()).then(d=>{document.getElementById('status').innerHTML='Online<br>IP: '+d.ip+'<br>RSSI: '+d.rssi+'<br>Uptime: '+d.uptime;});}
function addDevice(){fetch('/api/device/add?name='+encodeURIComponent(deviceName.value)+'&emitter='+deviceEmitter.value).then(r=>r.text()).then(t=>{toast(t);loadDevices();});}
function startLearning(){fetch('/api/learn/start').then(r=>r.text()).then(toast);}
function getLearned(){fetch('/api/learn/status').then(r=>r.text()).then(t=>learnResult.innerText=t);}
function saveCommand(){fetch('/api/command/save?device='+encodeURIComponent(cmdDevice.value)+'&command='+encodeURIComponent(cmdName.value)).then(r=>r.text()).then(t=>{cmdResult.innerText=t;loadCommands();});}
function sendCommand(){const c=savedCommands.value;if(!c)return;fetch('/api/command/send?device='+encodeURIComponent(cmdDevice.value)+'&command='+encodeURIComponent(c)).then(r=>r.text()).then(t=>cmdResult.innerText=t);}
function deleteCommand(){const c=savedCommands.value;if(!c)return;fetch('/api/command/delete?device='+encodeURIComponent(cmdDevice.value)+'&command='+encodeURIComponent(c)).then(r=>r.text()).then(t=>{cmdResult.innerText=t;loadCommands();});}
function enablePass(){fetch('/api/passthrough/on');toast('Pass Through Enabled');}
function disablePass(){fetch('/api/passthrough/off');toast('Pass Through Disabled');}
function rebootESP(){fetch('/api/reboot',{method:'POST'});}


function removeDeviceByName(device){
    if(!confirm(`Delete "${device}"?`)) return;
    fetch('/api/device/delete?name='+encodeURIComponent(device),{method:'POST'})
    .then(r=>r.text())
    .then(t=>{
        toast(t);
        if(selectedDevice===device){
            selectedDevice=null;
            showDashboard();
        }
        loadDevices();
    });
}


async function loadDevices(){
    const devices=await (await fetch('/api/device/list')).json();

    deviceGrid.innerHTML='';
    cmdDevice.innerHTML='';
    deviceAdminList.innerHTML='';

    devices.sort().forEach(device=>{
        const d=document.createElement('div');
        d.className='device-card';
        d.textContent=device;
        d.onclick=()=>selectDevice(device);
        deviceGrid.appendChild(d);

        const o=document.createElement('option');
        o.value=device;
        o.textContent=device;
        cmdDevice.appendChild(o);
        const row=document.createElement('div');
        row.className='device-admin-row';

        const label=document.createElement('span');
        label.textContent=device;

        const deleteButton=document.createElement('button');
        deleteButton.className='delete-btn';
        deleteButton.textContent='Delete';
        deleteButton.onclick=()=>removeDeviceByName(device);

        row.appendChild(label);
        row.appendChild(deleteButton);

        deviceAdminList.appendChild(row);
    });

    if(devices.length && !selectedDevice){
        selectedDevice=devices[0];
    }

    loadCommands();
}

async function loadCommands(){
    const device=selectedDevice || cmdDevice.value;
    if(!device) return;

    const commands=await (await fetch('/api/command/list?device='+encodeURIComponent(device))).json();

    const savedLayout=loadLayout(device);
    if(savedLayout){
      commands.sort((a,b)=>savedLayout.indexOf(a)-savedLayout.indexOf(b));
    }
    currentCommands=[...commands];
    savedCommands.innerHTML='';

    commands.forEach(command=>{
        const o=document.createElement('option');
        o.value=command;
        o.textContent=command;
        savedCommands.appendChild(o);
    });

    remoteButtons.innerHTML='';
    commands.forEach(command=>{
      const button=document.createElement('button');
      button.innerText=command;
      button.className='remote-item';
      button.draggable=editMode;
      button.dataset.command=command;
      button.onclick=()=>{if(!editMode) quickSend(command);};
      button.addEventListener('dragstart',dragStart);
      button.addEventListener('dragover',dragOver);
      button.addEventListener('drop',dropItem);
      remoteButtons.appendChild(button);
    });
}

function quickSend(command){
    const device=selectedDevice || cmdDevice.value;
    if(!device) return;
    fetch('/api/command/send?device='+encodeURIComponent(device)+'&command='+encodeURIComponent(command));
    toast('Sent: '+command);
}


function getLayoutKey(device){return `layout_${device}`;}

function renderLayoutEditor(commands){
 const el=document.getElementById('layoutCommands');
 if(!el)return;
 const selected=new Set(loadLayout(selectedDevice)||[]);
 el.innerHTML=commands.map(c=>
   `<label style="display:block;margin:6px 0">
      <input type="checkbox" value="${c}" ${selected.has(c)?'checked':''}>
      ${c}
    </label>`).join('');
}

function saveSelectedLayout(){
 if(!selectedDevice){toast('Select a device');return;}
 const cmds=[...document.querySelectorAll('#layoutCommands input:checked')].map(x=>x.value);
 saveLayout(selectedDevice,cmds);
 currentCommands=cmds;
 renderRemoteButtons(cmds);
 toast('Layout Saved');
}

function renderRemoteButtons(commands){
 const el=document.getElementById('remoteButtons');
 if(!el)return;
 if(!commands.length){
   el.innerHTML='<div>No remote layout configured.</div>';
   return;
 }
 el.innerHTML='';
 commands.forEach(c=>{
   const b=document.createElement('button');
   b.textContent=c;
   b.onclick=()=>sendCommand(c);
   el.appendChild(b);
 });
}


function saveLayout(device,commands){localStorage.setItem(getLayoutKey(device),JSON.stringify(commands));}
function loadLayout(device){try{return JSON.parse(localStorage.getItem(getLayoutKey(device)));}catch(e){return null;}}

function dragStart(e){draggedCommand=e.target.dataset.command;e.target.classList.add('dragging');}
function dragOver(e){e.preventDefault();}
function dropItem(e){
 e.preventDefault();
 const target=e.target.dataset.command;
 const from=currentCommands.indexOf(draggedCommand);
 const to=currentCommands.indexOf(target);
 if(from<0||to<0)return;
 currentCommands.splice(from,1);
 currentCommands.splice(to,0,draggedCommand);
 buildRemote(currentCommands);
}
function toggleEditMode(){
 editMode=!editMode;
 document.getElementById('saveLayoutBtn').style.display=editMode?'block':'none';
 buildRemote(currentCommands);
 toast(editMode?'Layout Edit Mode':'Layout Locked');
}
function saveCurrentLayout(){
 if(!selectedDevice)return;
 saveLayout(selectedDevice,currentCommands);
 editMode=false;
 document.getElementById('saveLayoutBtn').style.display='none';
 buildRemote(currentCommands);
 toast('Layout Saved');
}


function removeDevice(){
 const device=document.getElementById('removeDeviceSelect')?.value;
 if(!device) return;
 if(!confirm('Delete "'+device+'"?')) return;
 fetch('/api/device/delete?name='+encodeURIComponent(device),{method:'POST'})
 .then(r=>r.text())
 .then(t=>{toast(t); if(selectedDevice===device){selectedDevice=null; showDashboard();} loadDevices();});
}

window.addEventListener('load',()=>{
    refreshStatus();
    loadDevices();
});
</script>
</body>
</html>
)rawliteral";
