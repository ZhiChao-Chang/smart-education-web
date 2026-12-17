import {createHash,createHmac} from 'node:crypto'
import {createConnection,isIPv4} from 'node:net'
import {createInterface} from 'node:readline/promises'
import {pathToFileURL} from 'node:url'
import {firmware} from './firmware.mjs'

export function upload(ip,key,image,port=3232){
 const code=key.replaceAll(' ','').toUpperCase()
 if(!isIPv4(ip)||!/^[0-9A-F]{12}$/.test(code))throw Error('请核对手表 IP 和 12 位更新码。')
 const header=Buffer.alloc(68)
 header.writeUInt32BE(image.length)
 createHash('sha256').update(image).digest().copy(header,4)
 createHmac('sha256',code).update(header.subarray(0,36)).digest().copy(header,36)
 return new Promise((resolve,reject)=>{
  const socket=createConnection({host:ip,port})
  let buffer='',sent=false
  function fail(err){socket.destroy();reject(err)}
  socket.setTimeout(30000,()=>fail(Error('传输超时，请在手表上重新开启更新。')))
  socket.on('error',fail)
  socket.on('close',()=>reject(Error('连接中断，请检查手表。')))
  socket.on('connect',()=>socket.write(header))
  socket.on('data',chunk=>{
   buffer+=chunk.toString()
   if(buffer.length>32)return fail(Error('响应格式错误。'))
   while(buffer.includes('\n')){
    const split=buffer.indexOf('\n')
    const line=buffer.slice(0,split)
    buffer=buffer.slice(split+1)
    if(!sent&&line==='READY'){
     sent=true;socket.write(image)
    }else if(sent&&line==='OK'){
     resolve();socket.end()
    }else return fail(Error('手表拒绝了本次更新。请核对更新码及固件。'))
   }
  })
 })
}

if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url){
 const rl=createInterface({input:process.stdin,output:process.stdout})
 try{
  const file=await firmware('OTA')
  console.log('请在手表点「连接与更新 → 无线更新」，全程保持供电。')
  const ip=(await rl.question('手表 IP > ')).trim()
  const code=(await rl.question('一次性更新码 > ')).trim()
  console.log('正在发送 SAIL 固件，请查看手表进度…')
  await upload(ip,code,file)
  console.log('手表已校验固件，即将自动重启。')
 }catch(error){console.error(error.message);process.exitCode=1}
 finally{rl.close()}
}
