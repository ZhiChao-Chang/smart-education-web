import {createServer} from 'node:http'
import {access,readFile} from 'node:fs/promises'
import {createHash,randomBytes} from 'node:crypto'
import {resolve,extname} from 'node:path'
import {fileURLToPath} from 'node:url'
import {networkInterfaces} from 'node:os'
import {execFile} from 'node:child_process'
import qrcode from '../tools/vendor/qrcode.mjs'
import {createNetwork} from './sessions.mjs'

const root=fileURLToPath(new URL('../docs/',import.meta.url))
const types={'.html':'text/html; charset=utf-8','.js':'text/javascript','.mjs':'text/javascript','.css':'text/css','.svg':'image/svg+xml','.png':'image/png','.webp':'image/webp','.m4a':'audio/mp4','.wasm':'application/wasm'}
const admin=randomBytes(32).toString('base64url'),hub=createNetwork()
const available=()=>Object.values(networkInterfaces()).flat().filter(x=>x.family==='IPv4'&&!x.internal&&/^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(x.address)).map(x=>x.address)
const loopback='127.0.0.1'
let lan=null,ip='',port
function setLAN(address){
 if(lan){lan.close();lan.closeAllConnections();lan=null;ip='';hub.clear()}
 if(!address)return
 if(!available().includes(address))throw Error('网络地址不可用。')
 return new Promise((ok,fail)=>{
  const server=createServer(handler)
  server.on('error',()=>fail(Error('无法使用所选网络，请切换网络后重试。')))
  server.listen(port,address,()=>{lan=server;ip=address;ok()})
 })
}
async function handler(req,res){
 const json=(status,data)=>{res.writeHead(status,{'Content-Type':'application/json'});res.end(JSON.stringify(data))}
 res.setHeader('Cache-Control','no-store')
 res.setHeader('Referrer-Policy','no-referrer')
 res.setHeader('X-Content-Type-Options','nosniff')
 res.setHeader('X-Frame-Options','DENY')
 try{
  const local=req.socket.localAddress===loopback
  if(req.headers.host!==(local?loopback:ip)+':'+port)return json(403,{})
  const origin='http://'+req.headers.host,path=new URL(req.url,origin).pathname
  if(req.method==='POST'&&path==='/sync'&&req.headers.origin===origin&&req.headers['content-type']==='application/json'){
   let raw='';req.setEncoding('utf8')
   for await(const chunk of req){raw+=chunk;if(raw.length>36000)return json(413,{})}
   const data=JSON.parse(raw),token=req.headers.authorization?.replace(/^Bearer /,'')
   if(local&&token===admin){
    if(data.op==='network')await setLAN(data.address)
    if(data.op==='revoke')hub.revoke(data.id)
    if(data.op==='clear')hub.clear()
    if(data.op==='issue'){
     const ticket=hub.issue(data)
     const address='http://'+(ip||loopback)+':'+port+'/?live=1#pair='+ticket
     const qr=qrcode(0,'M');qr.addData(address);qr.make()
     return json(200,{address,qr:qr.createDataURL(5,20)})
    }
    return json(200,{...hub.roster(),ip,interfaces:available()})
   }
   if(data.ticket){
    const issued=hub.join(data.ticket,data.watch===1)
    return json(200,{token:issued,...hub.exchange(issued,{watch:data.watch,active:data.active})})
   }
   const result=hub.exchange(token,data)
   return result?json(200,result):json(401,{})
  }
  if(req.method!=='GET')return json(403,{})
  if(local&&path.startsWith('/watch/')){
   const bundle=new URL('./vendor/esptool.js',import.meta.url)
   if(path==='/watch/available'){
    try{
     await access(bundle)
     await access(new URL('./windows/SAIL-USB.bin',import.meta.url))
     return json(200,{})
    }catch{return json(404,{})}
   }
   if(path==='/watch/esptool.js'){
    const script=await readFile(bundle)
    res.writeHead(200,{'Content-Type':'text/javascript'})
    return res.end(script)
   }
   if(path==='/watch/usb.bin'){
    const {firmware}=await import('./windows/firmware.mjs')
    const image=await firmware('USB')
    res.writeHead(200,{'Content-Type':'application/octet-stream','X-Image-MD5':createHash('md5').update(image).digest('hex')})
    return res.end(image)
   }
   return json(404,{})
  }
  if(local&&path==='/connect'){
   const page=await readFile(new URL('./connect.html',import.meta.url))
   res.writeHead(200,{'Content-Type':'text/html;charset=utf-8'});return res.end(page)
  }
  const file=resolve(root,'.'+(path==='/'?'/index.html':decodeURIComponent(path)))
  if(!file.startsWith(root)||!Object.hasOwn(types,extname(file)))return json(404,{})
  const body=await readFile(file)
  res.writeHead(200,{'Content-Type':types[extname(file)]});res.end(body)
 }catch{json(400,{error:'无法执行，请核对配对链接、角色和当前状态。'})}
}
const server=createServer(handler)
server.listen(0,loopback,()=>{
 port=server.address().port
 const url='http://127.0.0.1:'+port+'/connect#'+admin
 console.log('SAIL 联动演示已启动。保持窗口打开，结束后按 Control+C。')
 if(process.env.SAIL_TEST)process.send?.(url)
 else {
  console.log('请在本机浏览器打开以下管理地址，勿分享给他人。\n'+url)
  if(process.platform==='darwin')execFile('open',[url])
 }
})
setInterval(hub.tick,1000).unref()
