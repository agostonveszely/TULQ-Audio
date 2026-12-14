import Store from '../store'
import {products} from '../../lib/catalog.mjs'
import {db,env,read} from '../../lib/db'
import {notFound} from 'next/navigation'
export const dynamic='force-dynamic'
export default async function Page({params}:{params:Promise<{path?:string[]}>}){
 const {path=[]}=await params,route=path.join('/')||'home'
 let catalog:any[]=products,releases=[],pages=[],demos=[]
 const connected=!!env.SUPABASE_SERVICE_ROLE_KEY
 if(connected){
 const d=db()
 ;[catalog,releases,pages,demos]=await Promise.all([read(d.from('products').select('*').eq('visible',true).order('id')),read(d.from('releases').select('id,product,version,platform,format,bytes,sha256,notes,released').eq('published',true).order('released',{ascending:false})),read(d.from('pages').select('*')),read(d.from('demos').select('*').eq('published',true))])
 }
 if(!['home','plugins','downloads','support','bundles','about','our-team','account','cart','admin','privacy','terms','refunds','eula',...catalog.map(p=>'plugins/'+p.id)].includes(route))notFound()
 return <Store {...{route,catalog,releases,pages,demos,connected}}/>
}
