import {test} from 'node:test'
import assert from 'node:assert/strict'
import {createHmac,createHash} from 'node:crypto'
import {createServer} from 'node:net'
import {once} from 'node:events'
import {createNetwork} from '../sessions.mjs'
import {upload} from '../windows/update.mjs'
import {cards,version} from '../watch.mjs'
import {demoClass,secondClass} from '../../docs/classdemo.js'

function setup(){
 const hub=createNetwork()
 const link=(role,device)=>hub.join(hub.issue({role,device}))
 const token=link('student','watch')
 const watch=(body={})=>hub.exchange(token,{watch:1,...body})
 const parent=link('parent')
 let n=0
 const send=(role,action)=>hub.exchange(role,{id:(++n).toString(16).padStart(16,'0'),action}).view
 const pause=value=>send(parent,{type:'device',device:'watch',value})
 const logs=()=>hub.exchange(parent).view.people[0].logs
 return {hub,watch,link,send,pause,logs}
}
test('实表使用固定题库，按绑定学生返回索引，不返回日志或作品',()=>{
 const {hub,watch,link}=setup()
 const r=watch()
 for(const room of [demoClass(),secondClass()])for(const p of room.people){
  assert.equal(version(p),r.version)
  assert.deepEqual(cards(p).map(d=>d.length),[16,64])
 }
 assert.ok(JSON.stringify(r).length<256)
 assert.equal(r.view,undefined)
 assert.equal(r.lock,'')
 assert.equal(r.next.length,2)
 assert.throws(()=>hub.exchange(link('parent'),{watch:1}))
 assert.throws(()=>hub.join(hub.issue({role:'student',device:'tablet'}),true))
})
test('自评写入同一学生，重发去重，题库版本和暂停状态生效',()=>{
 const {watch,logs,pause,send,link}=setup()
 const n=logs().length
 for(const [i,deck,mode] of [[0,'earth','meaning'],[1,'decimal','times']]){
  const {version,next}=watch()
  const action={type:'attempt',row:next[i][0],ok:i===0,self:true,deck,mode}
  const packet={action,id:'f'.repeat(15)+i,version}
  assert.throws(()=>watch({...packet,version:'bad'}))
  pause(true)
  assert.equal(watch(packet).accepted,false)
  assert.match(watch().lock,/家长/)
  assert.equal(watch().next,undefined)
  pause(false)
  assert.equal(watch(packet).accepted,true)
  assert.equal(watch(packet).accepted,true)
  assert.equal(logs().length,n+i+1)
  const last=logs().at(-1)
  assert.equal(last.mode,'self')
  assert.equal(last.device,'watch')
  assert.equal(last.deck,deck)
  assert.equal(last.ok,action.ok)
 }
 const teacher=link('teacher')
 send(teacher,{type:'class',mode:'math'})
 assert.match(watch().lock,/课堂/)
 send(teacher,{type:'class',mode:'end'})
 assert.equal(watch().lock,'')
 send(link('school'),{type:'pause',to:'all',value:true})
 assert.match(watch().lock,/学校/)
})
test('无线更新先鉴权再传数据，错误更新码不发送固件',async t=>{
 const image=Buffer.alloc(65537,7),code='FE123456ABCD'
 const received=[]
 const server=createServer(socket=>{
  let buffer=Buffer.alloc(0),ready=false
  socket.on('data',data=>{
   buffer=Buffer.concat([buffer,data])
   if(!ready&&buffer.length>=68){
    assert.equal(buffer.length,68)
    if(!createHmac('sha256',code).update(buffer.subarray(0,36)).digest().equals(buffer.subarray(36)))return socket.end('FAIL\n')
    assert.equal(buffer.readUInt32BE(),image.length)
    assert.ok(createHash('sha256').update(image).digest().equals(buffer.subarray(4,36)))
    buffer=Buffer.alloc(0);ready=true;socket.write('REA');socket.write('DY\n')
   }else if(ready&&buffer.length===image.length){
    received.push(buffer);socket.end('OK\n')
   }
  })
 })
 t.after(()=>server.close())
 server.listen(0,'127.0.0.1');await once(server,'listening')
 const send=key=>upload('127.0.0.1',key,image,server.address().port)
 await assert.rejects(send('FFFF FFFF FFFF'))
 assert.equal(received.length,0)
 await send('fe12 3456 abcd')
 assert.deepEqual(received,[image])
})
