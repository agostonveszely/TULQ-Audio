import test from 'node:test'
import assert from 'node:assert/strict'
import {generateKeyPairSync,verify} from 'node:crypto'
import {quote,products} from '../lib/catalog.mjs'
import {owns,testKey,certificate} from '../lib/access.mjs'
const catalog=[...products,{id:'both',members:['curvy','miltiades'],eur:6900}].map(p=>({...p,enabled:true}))
const releases=products.map(p=>({product:p.id,published:true}))
test('bundle grants each product once',()=>assert.deepEqual(quote(['both'],'eur',catalog,releases).items,products.map(x=>x.id)))
test('trusted price',()=>assert.equal(quote(['curvy'],'eur',catalog,releases).lines[0].price_data.unit_amount,3900))
for(const ids of [[],['unknown'],['both','curvy'],['curvy','curvy']])test('reject '+ids,()=>assert.throws(()=>quote(ids,'eur',catalog,releases)))
test('unpublished, disabled and unpriced fail closed',()=>{
 assert.throws(()=>quote(['curvy'],'eur',catalog,[]))
 assert.throws(()=>quote(['curvy'],'eur',products,releases))
 assert.throws(()=>quote(['curvy'],'usd',catalog,releases))
})
test('ownership, product, revocation and expiry',()=>{
 const l={owner:'a',product:'curvy',revoked:false}
 assert(owns([l],'a','curvy'))
 for(const change of [{owner:'b'},{product:'miltiades'},{revoked:true},{expires:'2000-01-01'}])assert(!owns([{...l,...change}],'a','curvy'))
})
test('reject production payment keys',()=>assert.throws(()=>testKey('sk_live_')))
test('signed offline certificate and tamper rejection',()=>{
 const {privateKey,publicKey}=generateKeyPairSync('ed25519')
 const {payload,signature}=certificate(privateKey,'license','curvy','device',null)
 const valid=x=>verify(null,Buffer.from(x),publicKey,Buffer.from(signature,'base64url'))
 assert(valid(payload));assert(!valid(payload+'x'))
})
