export const products=[
{id:'curvy',name:'Curvy',category:'Dynamics & saturation',eur:3900,usd:null,description:'Push the input, shape the compression curve and bring out harmonics in five bands.',image:'/curvy.jpg',features:{Input:'Move from clean gain to asymmetric tube clipping.',Saturation:'Drive five bands independently, split at 120 Hz, 500 Hz, 2 kHz and 6.5 kHz.',Curve:'Control how quickly compression builds with input level.',Mix:'Blend the compressed signal with the dry track.',Limiter:'Switch the output limiter with the lamp.'},spec:'Mono / stereo · VST3 project for macOS and Windows x64. Logic requires an Audio Unit.',installation:'Copy the entire Curvy.vst3 bundle to ~/Library/Audio/Plug-Ins/VST3 on macOS or C:\\Program Files\\Common Files\\VST3 on Windows. Rescan your host.'},
{id:'miltiades',name:'MILTIADES',category:'Guitar amplifiers',eur:4900,usd:null,description:'An experimental guitar combo inspired by the sharp edge of ’90s alternative rock.',features:{Drive:'Select the clean or drive channel.',Bright:'Independent brightness switch in the prototype.',Chorus:'Onboard modulation switch in the prototype.'},spec:'Experimental Apple Silicon project. Native release validation pending.',installation:'Installation guidance will follow a verified release.'}]
export function quote(ids, currency, catalog, releases){
 if(!Array.isArray(ids)||!ids.length||ids.length>30||!['eur','usd'].includes(currency))throw Error('Invalid cart')
 const grants=new Set()
 const lines=ids.map(id=>{
 const p=catalog.find(x=>x.id===id),price=p?.['sale_'+currency]??p?.[currency]
 if(!p?.enabled||!Number.isSafeInteger(price)||price<50)throw Error('Unavailable')
 for(const item of p.members?.length?p.members:[id]){
 if(grants.has(item)||!releases.some(r=>r.product===item&&r.published))throw Error('Invalid entitlement')
 grants.add(item)}
 return {price_data:{currency,unit_amount:price,product_data:{name:p.name}},quantity:1}
 })
 return {lines,items:[...grants]}
}
