// Only the two fixed demonstration decks are embedded in the watch.
import {createHash} from 'node:crypto'
import {pool,nextRow,count} from '../docs/model.js?v=school2'
import {blocked} from '../docs/campus.js'
export const subjects=[['earth','meaning'],['decimal','times']]
const apps=p=>subjects.map(([deck,mode])=>{
 const app=p.apps.find(a=>a.deck===deck&&a.mode===mode)
 if(!app)throw Error('手表题库不可用')
 return app
})
export const cards=p=>apps(p).map(a=>pool(a,p).map(row=>row.slice(0,2)))
export const version=p=>createHash('sha256').update(JSON.stringify(cards(p))).digest('hex').slice(0,16)
export function watchLock(room,p,now){
 return blocked(room,p,'watch',now)||(room.classTry?'课堂进行中':'')
}
export function watchView(room,p,now){
 const lock=watchLock(room,p,now)
 const time=now.getHours()*3600+now.getMinutes()*60+now.getSeconds()
 const view={watch:1,time,lock,version:version(p)}
 if(!lock)view.next=apps(p).map(app=>{
  const q=nextRow(p,app)
  const index=pool(app,p).findIndex(row=>row[0]===q[0])
  return [index,app.goal-count(p,app)%app.goal]
 })
 return view
}
