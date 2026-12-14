'use client'
import {useEffect,useRef,useState} from 'react'
export default function Player({demos}){
 const ref=useRef<any>(null),canvas=useRef<HTMLCanvasElement>(null)
 const [index,I]=useState(0),[wet,W]=useState(false),[playing,P]=useState(false),[volume,V]=useState(.7),[time,T]=useState(0),[duration,D]=useState(0),[status,S]=useState('')
 const demo=demos[index]
 useEffect(()=>()=>{ref.current?.ctx.close();ref.current=null},[index])
 function mix(active){
 W(active)
 const r=ref.current;if(!r?.gains)return
 const now=r.ctx.currentTime
 r.gains.forEach((g,i)=>{g.gain.cancelScheduledValues(now);g.gain.setTargetAtTime(i===Number(active)?r.levels[i]:0,now,.008)})
 }
 async function toggle(){
 if(ref.current?.gains){const c=ref.current.ctx;if(playing)await c.suspend();else await c.resume();P(!playing);return}
 const ctx=new AudioContext(),r:any={ctx};ref.current=r;S('Loading…')
 try{
 await ctx.resume()
 const buffers=await Promise.all([demo.dry,demo.wet].map(async url=>ctx.decodeAudioData(await (await fetch(url)).arrayBuffer())))
 if(ref.current!==r)return
 if(buffers[0].length!==buffers[1].length)throw Error()
 const out=ctx.createGain();out.connect(ctx.destination);out.gain.value=volume;r.out=out
 const levels=[demo.dry_lufs,demo.wet_lufs];r.levels=levels.map(l=>10**((Math.min(...levels)-l)/20))
 r.gains=buffers.map((b,i)=>{const g=ctx.createGain();g.connect(out);g.gain.value=i===Number(wet)?r.levels[i]:0;return g})
 const samples=buffers[0].getChannelData(0),c=canvas.current.getContext('2d')
 c.fillStyle='#ed9769';c.clearRect(0,0,900,100)
 for(let i=0;i<900;i+=3){let peak=0;for(let j=Math.floor(i*samples.length/900);j<(i+3)*samples.length/900;j++)peak=Math.max(peak,Math.abs(samples[j]));c.fillRect(i,50-peak*50,2,Math.max(1,peak*100))}
 const length=buffers[0].duration;D(length)
 r.start=(offset)=>{
 const at=ctx.currentTime+.03
 r.nodes?.forEach(n=>{n.onended=null;n.stop(at)})
 r.base=at-offset
 r.nodes=buffers.map((b,i)=>{const n=ctx.createBufferSource();n.buffer=b;n.connect(r.gains[i]);n.start(at,offset);return n})
 r.nodes[0].onended=()=>{if(ref.current===r){P(false);T(0);D(0);ctx.close();ref.current=null}}
 }
 r.start(0);P(true);S('')
 function tick(){if(ref.current!==r)return;T(Math.max(0,ctx.currentTime-r.base));requestAnimationFrame(tick)}tick()
 }catch{if(ref.current===r){ctx.close();ref.current=null;S('Unable to load aligned audio.')}}
 }
 if(!demo)return <p>Plugin renders haven’t been published yet.</p>
 return <><select aria-label="Example" disabled={status==='Loading…'} onChange={e=>{I(+e.target.value);P(false);D(0);T(0);S('')}}>{demos.map((d,i)=><option value={i} key={d.id}>{d.product} · {d.title}</option>)}</select>
 <p>Matched recorded examples · No live processing</p><canvas key={index} width="900" height="100" ref={canvas}/><input aria-label="Seek" className="w-full" type="range" min="0" max={duration} value={time} step=".01" disabled={!duration} onChange={e=>ref.current.start(+e.target.value)}/>
 <button disabled={status==='Loading…'} onClick={toggle}>{playing?'Pause':'Play'}</button>
 <button className="line" disabled={status==='Loading…'} onClick={()=>mix(!wet)}>{wet?'B · Processed':'A · Bypass'}</button>
 <label> Volume <input type="range" min="0" max="1" step=".01" value={volume} disabled={status==='Loading…'} onChange={e=>{V(+e.target.value);if(ref.current?.out)ref.current.out.gain.setTargetAtTime(+e.target.value,ref.current.ctx.currentTime,.01)}}/></label>{status}</>
}
