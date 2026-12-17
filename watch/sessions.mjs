// Keep the original pairing service authoritative for roles, time limits,
// action validation, revocation and duplicate submission handling.
import {createNetwork as createWebNetwork} from '../tools/sessions.mjs'
import {subjects,watchView,version,watchLock} from './watch.mjs'

function check(ok){
 if(!ok)throw Error('请检查手表配对、题库版本和答题信息。')
}

export function createNetwork(clock=Date.now){
 const hub=createWebNetwork(clock)
 const tickets=new Map()
 function issue(grant){
  const ticket=hub.issue(grant)
  for(const [key,expiry] of tickets)if(expiry<=clock())tickets.delete(key)
  if(grant.role==='student'&&grant.device==='watch')tickets.set(ticket,clock()+300000)
  return ticket
 }
 function join(ticket,watch=false){
  if(watch)check(tickets.has(ticket))
  tickets.delete(ticket)
  return hub.join(ticket)
 }
 function exchange(token,packet={}){
  if(packet.watch!==1)return hub.exchange(token,packet)
  const {action,id,active}=packet
  let result=hub.exchange(token,{active})
  if(!result)return null
  check(result.role==='student'&&result.device==='watch')
  let accepted=false
  if(action){
   const {deck,mode,row,ok}=action
   check(packet.version===version(result.view.people[0])&&action.type==='attempt'&&action.self===true&&
    subjects.some(([d,m])=>deck===d&&mode===m)&&Number.isInteger(row)&&typeof ok==='boolean'&&
    typeof id==='string'&&/^[a-f0-9]{16}$/.test(id))
   try{
    result=hub.exchange(token,{active,id,action:{type:'attempt',self:true,deck,mode,row,ok}})
    if(!result)return null
    accepted=true
   }catch(error){
    // A pause can arrive while a grade is in flight. A previously accepted
    // retry still succeeds through the shared session's deduplication.
    if(!watchLock(result.view,result.view.people[0],new Date(clock())))throw error
   }
  }
  return {...watchView(result.view,result.view.people[0],new Date(clock())),accepted}
 }
 return {...hub,issue,join,exchange,clear(){tickets.clear();hub.clear()}}
}
