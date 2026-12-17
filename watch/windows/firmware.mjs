import {readFile} from 'node:fs/promises'
import {createHash} from 'node:crypto'
export async function firmware(kind){
 const name='SAIL-'+kind+'.bin'
 const file=await readFile(new URL(name,import.meta.url))
 const manifest=await readFile(new URL('firmware.sha256',import.meta.url),'utf8')
 const expected=createHash('sha256').update(file).digest('hex')
 if(!manifest.split(/\r?\n/).includes(expected+'  '+name))throw Error('固件校验失败，请重新解压完整测试包。')
 // Reject other chips, truncated images and swapped USB / OTA artifacts.
 const app=kind==='USB'?65536:0
 if(file.length%4||file.length<app+65536||file[0]!==0xe9||file[app]!==0xe9||
  file.readUInt16LE(app+12)!==9||file.readUInt32LE(app+32)!==0xabcd5432)throw Error('固件格式或芯片不匹配。')
 return file
}
