const $ = id => document.getElementById(id);
let token = sessionStorage.getItem('israBusToken') || '';
let busesCache = [];

function timeLabel(value){
  if(!value) return '--:--';
  const [h,m] = value.split(':').map(Number);
  const suffix = h >= 12 ? 'م' : 'ص';
  const hour = h % 12 || 12;
  return `${hour}:${String(m).padStart(2,'0')} ${suffix}`;
}
async function loadBuses(){
  const area = encodeURIComponent($('areaFilter').value);
  $('busList').innerHTML = '<div class="loading">جاري تحميل الباصات...</div>';
  try{
    const response = await fetch(`/api/buses?area=${area}`);
    if(!response.ok) throw new Error('server');
    busesCache = await response.json();
    renderBuses(busesCache);
  }catch(e){
    $('busList').innerHTML = '<div class="empty">تعذر الاتصال بالخادم. تأكد من تشغيل برنامج C++.</div>';
    $('busCount').textContent = '0 باص';
  }
}
function renderBuses(buses){
  $('busCount').textContent = `${buses.length} باص`;
  if(!buses.length){$('busList').innerHTML='<div class="empty">لا توجد باصات مسجلة لهذه المنطقة حالياً.</div>';return;}
  $('busList').innerHTML = buses.map(bus=>`
    <article class="bus-card">
      <div class="card-top"><span class="bus-icon">🚌</span><span class="available">● متاح</span></div>
      <div class="area">${escapeHtml(bus.area)}</div>
      <div class="number"><span>رقم الباص</span><strong>${escapeHtml(String(bus.busNumber))}</strong></div>
      <div class="times">
        <div class="time-box"><small>موعد الذهاب</small><b>${timeLabel(bus.goTime)}</b></div>
        <div class="time-box"><small>موعد العودة</small><b>${timeLabel(bus.returnTime)}</b></div>
      </div>
      ${token ? `<div class="admin-actions"><button class="secondary" onclick="editBus(${bus.id})">تعديل</button> <button class="secondary" onclick="deleteBus(${bus.id})">حذف</button></div>` : ''}
    </article>`).join('');
}
function escapeHtml(value){return String(value).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));}
$('searchBtn').addEventListener('click',loadBuses);
$('areaFilter').addEventListener('change',loadBuses);
$('adminOpen').addEventListener('click',()=>{$('adminModal').classList.remove('hidden');showLogin();});
$('closeModal').addEventListener('click',()=>$('adminModal').classList.add('hidden'));
$('adminModal').addEventListener('click',e=>{if(e.target===$('adminModal'))$('adminModal').classList.add('hidden');});
function showLogin(){$('loginView').classList.remove('hidden');$('manageView').classList.add('hidden');$('loginMsg').textContent='';}
function showManage(){$('loginView').classList.add('hidden');$('manageView').classList.remove('hidden');resetForm();}
$('loginBtn').addEventListener('click',async()=>{
  $('loginMsg').textContent='جارٍ التحقق...';
  try{
    const r=await fetch('/api/login',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({password:$('adminPassword').value})});
    const d=await r.json(); if(!r.ok) throw new Error(d.error||'فشل الدخول');
    token=d.token;sessionStorage.setItem('israBusToken',token);showManage();loadBuses();
  }catch(e){$('loginMsg').textContent=e.message;}
});
function resetForm(){$('busForm').reset();$('editId').value='';$('formTitle').textContent='إضافة باص';$('manageMsg').textContent='';}
$('cancelEdit').addEventListener('click',resetForm);
$('busForm').addEventListener('submit',async e=>{
  e.preventDefault();
  const id=$('editId').value;
  const body={area:$('busArea').value,busNumber:$('busNumber').value.trim(),goTime:$('goTime').value,returnTime:$('returnTime').value};
  const url=id?`/api/buses/${id}`:'/api/buses';
  try{
    const r=await fetch(url,{method:id?'PUT':'POST',headers:{'Content-Type':'application/json','Authorization':`Bearer ${token}`},body:JSON.stringify(body)});
    const d=await r.json();if(!r.ok)throw new Error(d.error||'تعذر الحفظ');
    $('manageMsg').textContent=id?'تم تعديل بيانات الباص':'تمت إضافة الباص بنجاح';
    resetForm();loadBuses();
  }catch(err){$('manageMsg').textContent=err.message;}
});
window.editBus=id=>{
  const b=busesCache.find(x=>x.id===id);if(!b)return;
  $('editId').value=b.id;$('busArea').value=b.area;$('busNumber').value=b.busNumber;$('goTime').value=b.goTime;$('returnTime').value=b.returnTime;$('formTitle').textContent='تعديل بيانات الباص';$('manageMsg').textContent='';
  $('adminModal').classList.remove('hidden');$('loginView').classList.add('hidden');$('manageView').classList.remove('hidden');
};
window.deleteBus=async id=>{
  if(!confirm('هل أنت متأكد من حذف هذا الباص؟'))return;
  try{
    const r=await fetch(`/api/buses/${id}`,{method:'DELETE',headers:{'Authorization':`Bearer ${token}`}});
    const d=await r.json();if(!r.ok)throw new Error(d.error||'تعذر الحذف');loadBuses();
  }catch(e){alert(e.message);}
};
$('logoutBtn').addEventListener('click',()=>{token='';sessionStorage.removeItem('israBusToken');$('adminModal').classList.add('hidden');loadBuses();});
loadBuses();
