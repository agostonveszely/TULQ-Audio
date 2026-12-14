import {sign} from 'node:crypto'
export function owns(rows,owner,product,now=Date.now()){
 return rows.some(l=>l.owner===owner&&l.product===product&&l.revoked===false&&(!l.expires||Date.parse(l.expires)>now))
}
export function certificate(key,id,product,device,expiry){
 const now=Date.now()
 const payload=Buffer.from(JSON.stringify({v:1,id,product,device,issued:now,expires:Math.min(now+86400000,expiry?Date.parse(expiry):Infinity)})).toString('base64url')
 return {payload,signature:sign(null,Buffer.from(payload),key).toString('base64url')}
}
export function testKey(key){if(!key?.startsWith('sk_test_'))throw Error('Test only');return key}
