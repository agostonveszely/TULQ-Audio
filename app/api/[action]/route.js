import {createHash,createPrivateKey,randomUUID} from 'node:crypto'
import {db,env,read} from '../../../lib/db'
import {checkout,stripe,webhook} from '../../../lib/pay'
import {owns,certificate} from '../../../lib/access.mjs'
const ok=x=>Response.json(x,{headers:{'Cache-Control':'no-store'}})
const deny=(status=403)=>Response.json({error:'Request unavailable'},{status})
const editable=['products','pages','releases','demos']
const columns={customers:'blocked',licenses:'revoked',support:'status'}
export async function POST(req,{params}){
 const {action}=await params
 if(!env.SUPABASE_SERVICE_ROLE_KEY)return deny(503)
 const d=db()
 if(action==='webhook'){try{return await webhook(req,d)}catch{return deny(500)}}
 try{
 const origin=req.headers.get('origin')
 if((origin&&origin!==env.SITE_URL)||!req.headers.get('content-type')?.startsWith('application/json'))return deny()
 const ip=req.headers.get('x-vercel-forwarded-for')||'local'
 if(!await read(d.rpc('throttle',{k:createHash('sha256').update(ip).digest('hex')})))return deny(429)
 const raw=await req.text()
 if(raw.length>32000)return deny(413)
 const b=JSON.parse(raw)
 if(['support','newsletter'].includes(action)){
 if(!/^\S+@\S+\.\S+$/.test(b.email)||b.email.length>254)return deny(400)
 if(action==='support'){
 if(typeof b.message!=='string'||!b.message.trim()||b.message.length>5000)return deny(400)
 await read(d.from(action).insert({email:b.email,message:b.message}))
 }else await read(d.from(action).upsert({email:b.email.toLowerCase()}))
 return ok({})
 }
 const token=req.headers.get('authorization')?.split(' ')[1]
 if(!token)return deny(401)
 const {data:{user:u}}=await d.auth.getUser(token)
 if(!u?.email_confirmed_at)return deny(401)
 const customer=await read(d.from('customers').upsert({id:u.id,email:u.email}).select().single())
 if(customer.blocked)return deny()
 const owner=u.id,admin=u.app_metadata.role==='admin'
 if(action==='checkout')return ok(await checkout(d,u,b))
 if(action==='account'){
 const licenses=await read(d.from('licenses').select('*,activations(device)').eq('owner',owner))
 const orders=await read(d.from('orders').select().eq('owner',owner).not('payment','is',null))
 return ok({admin,licenses,orders})
 }
 if(action==='trial'){
 const p=await read(d.from('products').select().eq('visible',true).eq('id',b.product).gt('trial_days',0).single())
 await read(d.from('releases').select('id').eq('product',p.id).eq('published',true).limit(1).single())
 await read(d.from('licenses').insert({owner,product:p.id,devices:p.devices,expires:new Date(Date.now()+86400000*p.trial_days)}))
 return ok({})
 }
 if(action==='download'){
 const r=await read(d.from('releases').select().eq('id',b.id).eq('published',true).single())
 if(!owns(await read(d.from('licenses').select().eq('owner',owner).eq('product',r.product)),owner,r.product))return deny()
 const {signedUrl}=await read(d.storage.from('installers').createSignedUrl(r.path,90,{download:true}))
 await read(d.from('downloads').insert({owner,release:r.id}))
 return ok({url:signedUrl})
 }
 if(['activate','validate','deactivate'].includes(action)){
 if(!/^[a-f0-9]{64}$/.test(b.device)||!/^[a-f0-9]{64}$/.test(b.key))return deny()
 const key=action==='deactivate'?null:createPrivateKey({key:Buffer.from(env.ED25519_PKCS8_BASE64,'base64'),type:'pkcs8',format:'der'})
 if(key&&key.asymmetricKeyType!=='ed25519')return deny()
 const id=await read(d.rpc('authorize_device',{uid:owner,keytext:b.key,sku:b.product,dev:b.device,op:action}))
 if(!key)return ok({id})
 const l=await read(d.from('licenses').select().eq('id',id).eq('owner',owner).eq('revoked',false).single())
 return ok(certificate(key,id,l.product,b.device,l.expires))
 }
 if(!admin)return deny()
 const t=b.table
 if(action==='report'&&[...editable,...Object.keys(columns),'orders','downloads','audit','newsletter'].includes(t)){
 return ok(await read(d.from(t).select(t==='licenses'?'id,owner,product,expires,devices,revoked':'*').limit(1000)))
 }
 await read(d.from('audit').insert({actor:owner,action:action+':'+String(t).slice(0,30)}))
 if(action==='upload'){
 const bucket=b.private?'installers':'media'
 if(!b.private&&!/^(jpg|png|webp|wav|mp3|pdf)$/.test(b.ext))return deny()
 const path=randomUUID()+'.'+(b.private?'zip':b.ext)
 const {token}=await read(d.storage.from(bucket).createSignedUploadUrl(path))
 return ok({bucket,path,token,url:b.private?path:d.storage.from(bucket).getPublicUrl(path).data.publicUrl})
 }
 if(action==='discount'&&Number.isInteger(b.percent)&&b.percent>0&&b.percent<100&&/^[A-Z0-9]{3,30}$/.test(b.code)){
 const s=stripe(),coupon=await s.coupons.create({percent_off:b.percent,duration:'once'})
 await s.promotionCodes.create({promotion:{type:'coupon',coupon:coupon.id},code:b.code})
 return ok({})
 }
 if(action==='save'){
 if(editable.includes(t))await read(d.from(t).upsert(b.row))
 else if(Object.hasOwn(columns,t))await read(d.from(t).update({[columns[t]]:b.row[columns[t]]}).eq('id',b.row.id).select('id').single())
 else return deny()
 return ok({})
 }
 return deny(404)
 }catch{return deny(400)}
}
