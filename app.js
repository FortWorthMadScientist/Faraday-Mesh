const device=document.querySelector('#device');
const consent=document.querySelector('#consent');
const methods=[...document.querySelectorAll('[name=method]')];
const status=document.querySelector('#readiness');
const flashArea=document.querySelector('#flash-area');
const unavailable=document.querySelector('#disabled-button');
const launcher=document.querySelector('#launcher-download');
let verified=false, loaded=false, error='';
const serialSupported=window.isSecureContext && 'serial' in navigator;
function permissionAllowed(){
 try { return !document.permissionsPolicy?.allowsFeature || document.permissionsPolicy.allowsFeature('serial'); } catch {return true;}
}
function update(){
 const useUSB=methods[0].checked;
 document.querySelector('#usb-area').hidden=!useUSB;
 document.querySelector('#launcher-area').hidden=useUSB;
 launcher.setAttribute('aria-disabled',String(!device.value));
 launcher.tabIndex=device.value?0:-1;
 const canFlash=!!device.value&&consent.checked&&serialSupported&&permissionAllowed()&&verified&&loaded;
 flashArea.hidden=!canFlash; unavailable.hidden=canFlash;
 status.className='checkline';
 if(!serialSupported||!permissionAllowed()){status.textContent='Web Serial unavailable. Open directly in desktop Chrome or Edge over HTTPS.';status.classList.add('warn');}
 else if(error){status.textContent=error;status.classList.add('warn');}
 else if(!verified||!loaded){status.textContent='Checking firmware integrity and loading the installer…';}
 else if(!device.value){status.textContent='Select the matching hardware.';}
 else if(!consent.checked){status.textContent='Confirm the clean-install warning to continue.';}
 else {status.textContent='Firmware integrity verified · ready to connect';status.classList.add('good');}
}
device.addEventListener('change',()=>{consent.checked=false;update()});
consent.addEventListener('change',update);
methods.forEach(m=>m.addEventListener('change',()=>{consent.checked=false;update()}));
launcher.addEventListener('click',e=>{if(!device.value)e.preventDefault()});
update();
async function start(){
 if(!serialSupported||!permissionAllowed())return;
 try{
  const res=await fetch('release.json',{cache:'no-cache'});if(!res.ok)throw Error('Release catalog unavailable.');
  const release=await res.json();
  const manifestResponse=await fetch(release.manifest,{cache:'no-cache'});if(!manifestResponse.ok)throw Error('Firmware manifest unavailable.');
  const manifest=await manifestResponse.json();
  if(manifest.builds.length!==1||manifest.builds[0].chipFamily!=='ESP32-S3'||manifest.builds[0].parts.length!==1||manifest.builds[0].parts[0].offset!==0||new URL(manifest.builds[0].parts[0].path,new URL(release.manifest,location.href)).href!==new URL(release.fullImage,location.href).href)throw Error('Firmware manifest failed validation.');
  const firmwareResponse=await fetch(release.fullImage,{cache:'no-cache'});if(!firmwareResponse.ok)throw Error('Firmware image unavailable.');
  const bytes=await firmwareResponse.arrayBuffer();
  const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes))).map(n=>n.toString(16).padStart(2,'0')).join('');
  if(hash!==release.fullSha256)throw Error('Firmware checksum mismatch. Installation disabled.');
  verified=true;
  const script=document.createElement('script');script.type='module';script.src='https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module';
  const timeout=setTimeout(()=>{if(!loaded){error='Installer could not load. Check internet access or try Chrome/Edge directly.';update()}},20000);
  script.onerror=()=>{clearTimeout(timeout);error='Installer could not load. Check your connection and reload.';update()};
  document.head.append(script);
  await customElements.whenDefined('esp-web-install-button');clearTimeout(timeout);loaded=true;error='';update();
 }catch(e){error=e instanceof Error?e.message:'Firmware verification failed.';update();}
}
start();
