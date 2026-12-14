'use client'
import {useEffect,useState} from 'react'
import {createClient} from '@supabase/supabase-js'
let client
function auth(){return client??=createClient(process.env.NEXT_PUBLIC_SUPABASE_URL!,process.env.NEXT_PUBLIC_SUPABASE_ANON_KEY!)}
export async function api(action,data={}){
 const token=process.env.NEXT_PUBLIC_SUPABASE_URL?(await auth().auth.getSession()).data.session?.access_token:null
 const res=await fetch('/api/'+action,{method:'POST',headers:{'Content-Type':'application/json',...(token?{Authorization:'Bearer '+token}:{})},body:JSON.stringify(data)})
 if(!res.ok)throw Error('Request failed. Check sign-in, permissions and settings.')
 return res.json()
}
export default function Account({admin,connected,releases}){
 const [user,U]=useState<any>(),[info,I]=useState<any>(),[msg,M]=useState('')
 async function run(fn){M('Working…');try{M(await fn()||'Saved.')}catch(e){M(e.message)}}
 async function refresh(){I(await api('account'));return ''}
 useEffect(()=>{if(!connected)return
 const {data}=auth().auth.onAuthStateChange((event,session)=>{U(session?.user);if(!session)I(null);else setTimeout(()=>refresh().catch(e=>M(e.message)),0)})
 return ()=>data.subscription.unsubscribe()},[])
 async function submit(e){
 e.preventDefault()
 const data=Object.fromEntries(new FormData(e.target)),mode=e.nativeEvent.submitter.value
 run(async()=>{
 const url=location.origin+'/account',a=auth()
 const result=mode==='reset'?await a.resetPasswordForEmail(data.email,{redirectTo:url}):mode==='signup'?await a.signUp({...data,options:{emailRedirectTo:url}}):mode==='login'?await a.signInWithPassword(data):await a.updateUser({data:{name:data.name},...(data.password?{password:data.password}:{})})
 if(result.error)throw result.error
 return ['signup','reset'].includes(mode)?'Check your email for the link.':'Account updated.'
 })
 }
 return <><h2>{admin?'Store management':'My account'}</h2><p role="status">{msg}</p>
 {!connected?<p>Account services require a connected Supabase project.</p>:!user?<form onSubmit={submit}><input required type="email" placeholder="Email" name="email"/><input type="password" placeholder="Password" name="password"/><button value="login">Sign in</button><button value="signup">Register</button><button value="reset">Reset password</button></form>:<>
 <p>{user.email}</p><button className="line" onClick={()=>auth().auth.signOut()}>Sign out</button> {info?.admin&&<a href="/admin">Manage store →</a>}
 {admin?info?.admin?<Admin run={run}/>:<p>Administrator access required.</p>:<>
 <form onSubmit={submit}><input placeholder="Display name" name="name" defaultValue={user.user_metadata.name}/><input name="password" placeholder="New password" type="password"/><button value="update">Save profile</button></form>
 <h3>Licenses & updates</h3><button onClick={()=>run(async()=>{await refresh();return 'Library refreshed.'})}>Refresh purchases</button>
 {!info?.licenses.length&&<p>No licenses loaded. Test payments appear after verification.</p>}
 {info?.licenses.map(l=><details key={l.id}><summary>{l.product} · {l.revoked?'Revoked':l.expires||'Perpetual'}</summary>
 <code>{l.token}</code>{l.activations.map(a=><article key={a.device}><code>{a.device}</code><button onClick={()=>run(async()=>{await api('deactivate',{product:l.product,key:l.token,device:a.device});await refresh()})}>Deactivate</button></article>)}
 {!l.revoked&&(!l.expires||Date.parse(l.expires)>Date.now())&&releases.filter(r=>r.product===l.product).map(r=><article key={r.id}>{r.version} · {r.platform} / {r.format}<button onClick={()=>run(async()=>{location.href=(await api('download',{id:r.id})).url;return 'Download requested.'})}>Download</button></article>)}</details>)}
 <h3>Order history</h3>{info?.orders.map(o=><article key={o.id}>{o.created.slice(0,10)} · {o.items.join(', ')} · {o.amount/100} {o.currency} · Refunded {o.refunded/100}{o.receipt&&<a href={o.receipt}>Receipt</a>}{o.invoice&&<a href={o.invoice}>Invoice</a>}</article>)}</>}
 </>}</>
}
function Admin({run}){
 const [table,T]=useState('products'),[rows,R]=useState<any[]>([]),[row,E]=useState<any>({}),[upload,F]=useState('')
 const templates={products:{id:'',name:'',category:'',description:'',eur:3900,usd:null,features:{},visible:false,enabled:false,members:[],image:'',spec:'',installation:'',trial_days:0,devices:2},pages:{id:'banner',body:''},demos:{product:'',title:'',dry:'',wet:'',dry_lufs:-16,wet_lufs:-16,published:false},releases:{product:'',version:'',platform:'',format:'',bytes:0,sha256:'',path:'',notes:'',published:false}}
 async function load(t){R(await api('report',{table:t}));E(templates[t]||{})}
 useEffect(()=>{R([]);E({});run(()=>load(table))},[table])
 const field={customers:'blocked',support:'status',licenses:'revoked'}[table]
 const groups:Record<string,number>={}
 for(const r of rows){const key=table==='orders'?r.currency+' '+r.created.slice(0,7):r.release;groups[key]=(groups[key]||0)+(table==='orders'?(r.amount-r.refunded)/100:1)}
 return <><h3>Records</h3><select value={table} onChange={e=>T(e.target.value)}>{'products pages demos releases customers licenses support orders downloads newsletter audit'.split(' ').map(t=><option key={t}>{t}</option>)}</select>
 {['orders','downloads'].includes(table)&&<><p>{table==='orders'?'Net test sales by month':'Download links issued by release'} · up to 1,000 records</p>{Object.entries(groups).map(([k,v])=><article key={k}>{k}　{v}<meter max={Math.max(1,...Object.values(groups))} value={v}/></article>)}</>}
 {rows.map((r,i)=><details key={i}><summary>{r.name||r.title||r.email||r.id} {r.version}</summary><pre>{JSON.stringify(r,null,2)}</pre>{(templates[table]||field)&&<button onClick={()=>E(r)}>Edit record</button>}</details>)}
 {templates[table]&&<button onClick={()=>E({...templates[table]})}>New record</button>}
 {(templates[table]||row.id&&field)&&<form key={JSON.stringify(row)} onSubmit={e=>{e.preventDefault();const data=new FormData(e.currentTarget);run(async()=>{
 const next={...row}
 for(const [k,v] of data.entries())next[k]=['members','features'].includes(k)?JSON.parse(String(v)):['eur','usd','sale_eur','sale_usd','devices','trial_days','bytes','dry_lufs','wet_lufs'].includes(k)?v===''?null:Number(v):typeof row[k]==='boolean'?v==='true':v||null
 await api('save',{table,row:next});await load(table)
 })}}>
 {Object.keys(row).filter(k=>!field||k===field).map(k=><label key={k}>{k}　{typeof row[k]==='boolean'?<select name={k} defaultValue={String(row[k])}><option>true</option><option>false</option></select>:['features','members','description','body','notes'].includes(k)?<textarea name={k} defaultValue={typeof row[k]==='object'?JSON.stringify(row[k]):row[k]}/>:<input name={k} defaultValue={row[k]??''}/>}</label>)}<button>Save {table}</button></form>}
 <h3>Upload files</h3><p>Installers must be ZIP files. Other accepted files become public media. Copy the resulting fields into the record above.</p>
 <input type="file" accept=".zip,.jpg,.png,.webp,.mp3,.wav,.pdf" onChange={e=>{const file=e.target.files[0];if(file)run(async()=>{
 const ext=file.name.split('.').pop().toLowerCase(),a=await api('upload',{private:ext==='zip',ext})
 const {error}=await auth().storage.from(a.bucket).uploadToSignedUrl(a.path,a.token,file)
 if(error)throw error
 const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',await file.arrayBuffer())),n=>n.toString(16).padStart(2,'0')).join('')
 F([a.url,file.size,hash].join('\n'))
 })}}/><pre>{upload}</pre>
 <h3>Stripe test discount</h3><form onSubmit={e=>{e.preventDefault();const d=new FormData(e.currentTarget);run(async()=>{await api('discount',{code:d.get('code'),percent:Number(d.get('percent'))})})}}><input name="code" placeholder="CODE" required/><input name="percent" type="number" min="1" max="99" placeholder="Percent" required/><button>Create code</button></form></>
}
