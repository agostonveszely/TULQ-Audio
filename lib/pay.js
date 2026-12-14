import 'server-only'
import Stripe from 'stripe'
import {env,read} from './db'
import {testKey} from './access.mjs'
import {quote} from './catalog.mjs'
export function stripe(){return new Stripe(testKey(env.STRIPE_SECRET_KEY))}
export async function checkout(d,u,b){
 const s=stripe()
 const {lines,items}=quote(b.ids,b.currency,await read(d.from('products').select('*').eq('visible',true)),await read(d.from('releases').select('product,published')))
 const o=await read(d.from('orders').insert({owner:u.id,items,currency:b.currency}).select().single())
 const session=await s.checkout.sessions.create({mode:'payment',customer_email:u.email,line_items:lines,allow_promotion_codes:true,automatic_tax:{enabled:env.STRIPE_TAX==='true'},invoice_creation:{enabled:true},metadata:{order:o.id},success_url:env.SITE_URL+'/account?returned=1',cancel_url:env.SITE_URL+'/cart'})
 await read(d.from('orders').update({session:session.id}).eq('id',o.id).select().single())
 return {url:session.url}
}
export async function webhook(req,d){
 const s=stripe()
 let event
 try{event=s.webhooks.constructEvent(await req.text(),req.headers.get('stripe-signature'),env.STRIPE_WEBHOOK_SECRET)}catch{return new Response(null,{status:400})}
 if(event.livemode)return new Response(null,{status:400})
 const obj=event.data.object
 if(event.type==='charge.refunded'&&obj.payment_intent)await read(d.rpc('refund',{pid:obj.payment_intent,total:obj.amount_refunded}))
 if(['checkout.session.completed','checkout.session.async_payment_succeeded'].includes(event.type)&&obj.payment_status==='paid'&&obj.metadata?.order){
 const session=await s.checkout.sessions.retrieve(obj.id,{expand:['payment_intent.latest_charge','invoice']})
 if(session.payment_status!=='paid'||!session.payment_intent||session.livemode)throw Error()
 const oid=session.metadata.order
 await read(d.rpc('fulfill',{evt:event.id,oid,sid:obj.id,pid:session.payment_intent.id,total:session.amount_total,cur:session.currency,receipt_url:session.payment_intent.latest_charge?.receipt_url||null,invoice_url:session.invoice?.hosted_invoice_url||null}))
 const pending=await read(d.from('outbox').select().eq('id',oid).eq('sent',false).maybeSingle())
 if(pending&&env.RESEND_API_KEY){
 const result=await fetch('https://api.resend.com/emails',{method:'POST',headers:{Authorization:'Bearer '+env.RESEND_API_KEY,'Content-Type':'application/json','Idempotency-Key':'order-'+oid},body:JSON.stringify({from:env.MAIL_FROM,to:session.customer_email,subject:'TULQ Audio · Test order confirmed',text:'Your test licenses and downloads are in '+env.SITE_URL+'/account'})})
 if(!result.ok)throw Error()
 await read(d.from('outbox').update({sent:true}).eq('id',oid))
 }
 }
 return Response.json({received:true})
}
