import {readFileSync as read,writeFileSync as write} from 'node:fs'
import {products} from '../lib/catalog.mjs'
import {owner} from '../lib/team.mjs'
const portrait=read('public/agoston-tulok.jpg').toString('base64')
const css=read('app/style.css','utf8').replace('@import "tailwindcss";','')
const jpg=read('public/curvy.jpg').toString('base64')
write('TULQ-Preview.html',`<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>TULQ Audio · Offline preview</title>
<style>*{box-sizing:border-box}body{margin:0}a{color:inherit;text-decoration:none}button{border:none}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(320px,100%),1fr));gap:28px}${css}</style>
<header><a class="logo" href="#home">TULQ<span> AUDIO</span></a><nav><a href="#plugins">Plugins</a><a href="#downloads">Downloads</a><a href="#about">About</a><a href="#our-team">Our Team</a></nav><a id="bag" href="#cart"></a></header><main></main><footer>TULQ AUDIO　/　OFFLINE PREVIEW · SALES CLOSED</footer>
<script>
const catalog=${JSON.stringify(products)},photo="data:image/jpeg;base64,${jpg}",main=document.querySelector('main')
let cart=[],index=0
try{cart=JSON.parse(localStorage.tulqPreview||'[]')}catch{}
function change(id){cart=cart.includes(id)?cart.filter(i=>i!==id):cart.concat(id);try{localStorage.tulqPreview=JSON.stringify(cart)}catch{}render()}
function art(p){return '<div class="art">'+(p.image?'<img alt="Curvy interface" src="'+photo+'">':'<div class="amp"><div>TULQ　MILTIADES</div><b>MILTIADES</b><small>CONCEPT ILLUSTRATION</small></div>')+'</div>'}
function render(){
document.querySelector('#bag').textContent='Cart ('+cart.length+')'
const route=location.hash.slice(1)||'home',item=catalog.find(p=>p.id===route),p=item||catalog[index],items=catalog.filter(x=>cart.includes(x.id))
const section=(title,body)=>'<section><h2>'+title+'</h2>'+body+'</section>'
const cards=section('Studio plugins','<div class="grid">'+catalog.map(x=>'<a href="#'+x.id+'">'+art(x)+'<h3>'+x.name+' ↗</h3>'+x.category+'　€'+x.eur/100+'</a>').join('')+'</div>')
if(route==='cart')main.innerHTML=section('Your cart',items.map(x=>'<article>'+x.name+' · €'+x.eur/100+'<button data-id="'+x.id+'">Remove</button></article>').join('')+'<h3>€'+items.reduce((a,b)=>a+b.eur,0)/100+'</h3><a href="#plugins">Browse plugins →</a>')
else if(route==='plugins')main.innerHTML=cards
else if(route==='downloads')main.innerHTML=section('Downloads','No verified installers published yet.')
else if(route==='our-team')main.innerHTML='<section class="team"><img src="data:image/jpeg;base64,${portrait}" alt="${owner.name}"><div><h1>Our Team</h1><h2>${owner.name}</h2><small>${owner.role}</small><p>${owner.bio}</p><p>${owner.mission}</p><blockquote>${owner.quote}</blockquote></div></section>'
else if(route==='about')main.innerHTML=section('About TULQ','Audio tools for musicians and engineers. This local preview includes product browsing and a cart only.')
else main.innerHTML='<section class="hero '+p.id+'"><div><small><i></i> '+p.category+'</small><h1>'+p.name+'</h1><p>'+p.description+'</p>'+(item?'<strong>€'+p.eur/100+'</strong> ':'<a class="btn" href="#'+p.id+'">Explore '+p.name+' ↗</a> ')+(cart.includes(p.id)?'<a href="#cart">View cart →</a>':'<button class="line" data-id="'+p.id+'">Add to cart</button>')+'<em>Development preview · Sales closed</em></div>'+art(p)+(item?'':'<div class="selector">'+catalog.map((x,i)=>'<button aria-pressed="'+(index===i)+'" data-index="'+i+'">0'+(i+1)+'　'+x.name+'</button>').join('')+'</div>')+'</section>'+(item?section('Inside '+p.name,Object.entries({...p.features,Specifications:p.spec,Installation:p.installation}).map(([k,v])=>'<details><summary>'+k+'</summary><p>'+v+'</p></details>').join('')):'')+cards
}
main.onclick=e=>{if(e.target.dataset.id)change(e.target.dataset.id);if(e.target.dataset.index!=null){index=Number(e.target.dataset.index);render()}}
onhashchange=()=>{render();scrollTo(0,0)};render()
</script></html>`)
