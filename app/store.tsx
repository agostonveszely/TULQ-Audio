'use client'
import React,{useEffect,useState} from 'react'
import {motion} from 'motion/react'
import Image from 'next/image'
import Account,{api} from './account'
import Player from './player'
import {owner} from '../lib/team.mjs'
const links=['Plugins','Bundles','Downloads','Support','About','Our Team']
function Art({p}){
 return <div className={'art '+p.id}>{p.image?<Image priority width={1000} height={535} src={p.image} alt={p.name+' interface'} unoptimized={p.image.startsWith('https:')}/>:<div className="amp"><div>TULQ　{p.name}</div><b>{p.name}</b><small>CONCEPT ILLUSTRATION</small></div>}</div>
}
function Contact({support=false}){
 const [status,set]=useState('')
 return <form onSubmit={async e=>{e.preventDefault();set('Sending…');try{await api(support?'support':'newsletter',Object.fromEntries(new FormData(e.currentTarget)));set('Thank you. Your request was recorded.')}catch{set('Service unavailable. Please try again later.')}}}>
 <input name="email" type="email" aria-label="Email" placeholder="Email address" required/>{support&&<textarea name="message" aria-label="Question" placeholder="What can we help with?" required/>}<button>{support?'Send request':'Subscribe'}</button><p role="status">{status}</p></form>
}
export default function Store({route,catalog,releases,pages,demos,connected}){
 const [cart,update]=useState<string[]>([]),[currency,change]=useState('eur'),[index,select]=useState(0),[feature,show]=useState(0),[error,set]=useState(''),[consent,choose]=useState('')
 useEffect(()=>{try{update(JSON.parse(localStorage.cart||'[]').filter(id=>catalog.some(p=>p.id===id)));change(localStorage.currency==='usd'?'usd':'eur');choose(localStorage.choice||'ask')}catch{}},[])
 function save(next){update(next);localStorage.cart=JSON.stringify(next)}
 const selected=catalog.find(p=>route==='plugins/'+p.id),home=route==='home',p=selected||catalog[index],price=x=>x['sale_'+currency]??x[currency],money=n=>n==null?'Price pending':new Intl.NumberFormat('en',{style:'currency',currency}).format(n/100),items=catalog.filter(x=>cart.includes(x.id)),copy=id=>pages.find(x=>x.id===id)?.body
 const ready=x=>x.enabled&&price(x)>0&&(x.members?.length?x.members:[x.id]).every(id=>releases.some(r=>r.product===id))
 const list=catalog.filter(x=>selected?x!==selected:route==='bundles'?x.members?.length:!x.members?.length)
 const versions=releases.filter(r=>!selected||r.product===p.id)
 const checkout=async ids=>{try{location.href=(await api('checkout',{ids,currency})).url}catch{set('Sign in and check that all titles are available without duplicates. Checkout requires a configured test store.')}}
 return <>
 <header><a className="logo" href="/" aria-label="TULQ Audio home">TULQ<span> AUDIO</span></a><nav>{links.map(l=><a key={l} href={'/'+l.toLowerCase().replace(' ','-')} aria-current={route===l.toLowerCase().replace(' ','-')?'page':undefined}>{l}</a>)}</nav><div className="flex items-center gap-5"><a href="/account">My account</a><a href="/cart">Cart ({cart.length})</a></div></header>
 {copy('banner')&&<aside>{copy('banner')}</aside>}
 <main>
 {(home||selected)&&p&&<section className={'hero '+p.id}>
 <div><small><i/> {p.category}</small><h1>{p.name}</h1><p>{p.description}</p>
 <div className="flex gap-4 items-center flex-wrap">{home?<a className="btn" href={'/plugins/'+p.id}>Explore {p.name} ↗</a>:<strong>{money(price(p))}</strong>}
 {cart.includes(p.id)?<a href="/cart">View cart →</a>:price(p)!=null&&<button className="line" onClick={()=>save([...cart,p.id])}>Add to cart</button>}
 {selected&&p.trial_days>0&&releases.some(r=>r.product===p.id)&&<button onClick={()=>api("trial",{product:p.id}).then(()=>location.href="/account").catch(()=>set("Sign in first. One trial per account."))}>Free trial</button>}{selected&&ready(p)&&<button onClick={()=>checkout([p.id])}>Buy now</button>}</div>
 {!ready(p)&&<em>Development preview · Sales closed</em>}</div>
 <motion.div key={p.id} initial={false} whileHover={{scale:1.025}}><Art p={p}/></motion.div>
 {home&&<div className="selector">{catalog.map((x,i)=><button aria-pressed={i===index} key={x.id} onClick={()=>select(i)}>0{i+1}　{x.name}</button>)}</div>}
 </section>}
 {selected&&<section><small>Signal path · Visual guide</small><h2>Inside {p.name}</h2>
 {Object.keys(p.features).map((f,i)=><button className="line" key={f} aria-pressed={feature===i} onClick={()=>show(i)}>{f}</button>)}<p>{String(Object.values(p.features)[feature]||'')}</p>
 <details open><summary>Specifications & compatibility</summary><p>{p.spec}</p></details><details><summary>Installation</summary><p>{p.installation}</p>{p.manual&&<a href={p.manual}>Download manual ↗</a>}</details><details><summary>Where do I find my key and updates?</summary><p>Sign in to My account with your purchase email. All published versions for your licenses appear there.</p></details></section>}
 {(home||selected||route==='downloads')&&<section><h2>{selected?'Version history':home?'Latest releases':'Downloads'}</h2>{!versions.length&&<p>No verified installers published yet.</p>}{versions.map(r=><details key={r.id}><summary>{r.product}　{r.version} · {r.platform} / {r.format}</summary><p>{r.released} · {r.bytes} bytes<br/>SHA-256 {r.sha256}<br/>{r.notes}</p><a href="/account">Access downloads →</a></details>)}</section>}
 {(home||selected)&&<section><small>Listening room</small><h2>Before & after</h2><Player demos={demos.filter(x=>home||x.product===p.id)}/></section>}
 {(home||selected||['bundles','plugins'].includes(route))&&<section><small>TULQ Audio / Catalogue</small><h2>{selected?'Also explore':route==='bundles'?'Bundles':'Studio plugins'}</h2><div className="grid md:grid-cols-2 gap-10">{list.map(x=><a key={x.id} href={'/plugins/'+x.id}><Art p={x}/><h3>{x.name} ↗</h3>{x.category}　{money(price(x))}</a>)}{!list.length&&<p>No titles in this collection yet.</p>}</div></section>}
 {route==='cart'&&<section><h2>Your cart</h2>{items.map(x=><article key={x.id}>{x.name} · {money(price(x))}<button className="line" onClick={()=>save(cart.filter(id=>id!==x.id))}>Remove</button></article>)}{!items.length?<a href="/plugins">Browse plugins →</a>:<><h3>{money(items.every(x=>price(x)!=null)?items.reduce((s,x)=>s+price(x),0):null)}</h3>{items.every(ready)?<button onClick={()=>checkout(cart)}>Stripe test checkout</button>:<p>Checkout unavailable for this selection.</p>}<a href="/account"> My account →</a></>}</section>}
 {error&&<aside role="alert">{error}</aside>}
 {['account','admin'].includes(route)&&<section><Account admin={route==='admin'} connected={connected} releases={releases}/></section>}
 {route==='support'&&<section><h2>Support</h2><p>Include your operating system, DAW and plugin version. Keep keys and passwords private.</p>{connected?<Contact support/>:<p>Support opens with the connected store.</p>}</section>}
 {route==='our-team'&&<section className="team">
   <Image src="/agoston-tulok.jpg" width={1200} height={1156} priority alt="Ágoston Tulok" />
   <div>
     <h1>Our Team</h1>
     <h2>{owner.name}</h2>
     <small>{owner.role}</small>
     <p>{owner.bio}</p>
     <p>{owner.mission}</p>
     <blockquote>{owner.quote}</blockquote>
   </div>
 </section>}
 {route==='about'&&<section><h2>About TULQ</h2><p>{copy('about')||'We make audio tools for musicians and engineers, from multiband saturation to guitar amplification.'}</p></section>}
 {['privacy','terms','refunds','eula'].includes(route)&&<section><h2>{route.toUpperCase()}</h2><small>Draft · Professional review required before launch</small><p>{copy(route)||'Policy in preparation.'}</p></section>}
 {home&&connected&&<section><h2>Studio notes</h2><p>Receive product and release emails from TULQ Audio.</p><Contact/></section>}
 </main><footer><b>TULQ AUDIO</b>{['Support','Privacy','Terms','EULA','Refunds'].map(l=><a key={l} href={'/'+l.toLowerCase()}>{l}</a>)}<select aria-label="Currency" value={currency} onChange={e=>{localStorage.currency=e.target.value;change(e.target.value)}}><option value="eur">EUR</option><option value="usd">USD</option></select><button className="line" onClick={()=>choose('ask')}>Privacy choices</button></footer>
 {consent==='ask'&&<aside>Local storage keeps your cart, currency and sign-in. No analytics cookies. <button onClick={()=>{localStorage.choice='essential';choose('essential')}}>Essential only</button></aside>}</>
}
