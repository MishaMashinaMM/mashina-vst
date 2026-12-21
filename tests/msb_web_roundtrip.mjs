// SPDX-License-Identifier: GPL-3.0-only
// Independent upstream Web Library encoder plus native preflight after this step.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
const [root,input,output,empty]=process.argv.slice(2);
const load=async p=>import(pathToFileURL(resolve(root,'web',p)));
const {KIND,crc32,renamed}=await load('drums-library-core.mjs');
const {encodeMSB,MSB_SAMPLE_OFF}=await load('drum-sampler-backup.mjs');
const {encodeSampleBank,decodeSampleBank,emptySamples,stageSample}=await load('drums-sample-core.mjs');
const b=new Uint8Array(readFileSync(input)),h=new DataView(b.buffer);
const get=p=>h.getUint32(p,true);
assert.equal(String.fromCharCode(...b.slice(0,4)),'MSB1');
assert.equal(get(68),crc32(b.subarray(0,68)));
const current=b.slice(72,72+2892),kits=[];
assert.equal(get(24),crc32(current));
for(let i=0;i<8;i++){
 const start=72+2892+i*1184;
 kits.push(b.slice(start,start+1184));assert.equal(get(28+4*i),crc32(kits[i]));
}
const samples=b.slice(MSB_SAMPLE_OFF);
assert.equal(get(60),crc32(samples));assert.equal(samples.length,get(20));
assert.equal(decodeSampleBank(samples,490496).filter(Boolean).length,32);
const shape=(k,d)=>d.length===[2892,1184,0][k]; // native restore below verifies actual semantics, not just sizes
const musical={kits:{current,kits,projects:[]},samples};
assert.deepEqual(encodeMSB(musical,shape),b);
for(let i=0;i<8;i++)kits[i]=renamed(KIND.KIT,kits[0],'DESKTOP KIT '+(i+1));
current[602]=current[1210]=8;
current[576]=1;current[1184]=9;
// Firmware test fixture uses a valid global-level CC macro assigned to group 1.
current[2440]=1;current.set([3,8,7,1,4,0,127],2441);
let slots=stageSample(emptySamples(),0,{name:'DESKTOP KICK',rate:11025,pcm:new Int8Array(8192).fill(60)});
slots=stageSample(slots,16,{name:'DESKTOP SNARE',rate:22050,pcm:new Int8Array(8192).fill(-62)});
slots=stageSample(slots,31,{name:'FULL CAPACITY',rate:8000,pcm:new Int8Array(490496-16384).fill(63)});
musical.samples=encodeSampleBank(slots,490496);
const out=encodeMSB(musical,shape);assert.equal(out.length,MSB_SAMPLE_OFF+491520);
writeFileSync(output,out);
musical.samples=encodeSampleBank(emptySamples(),490496);
writeFileSync(empty,encodeMSB(musical,shape));
console.log('PASS: exact Web Library MSB encoder parity; full-size and empty sample fixtures');
