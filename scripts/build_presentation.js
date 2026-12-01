// Editable technical report slides for CSOPESY Major Output 2 (Multitasking OS).
// Requires npm package pptxgenjs (used to generate the provided PPTX).
const pptxgen = require('pptxgenjs');
const pptx = new pptxgen();
pptx.layout = 'LAYOUT_WIDE';
pptx.author = 'CSOPESY Project Group';
pptx.subject = 'Multitasking OS: scheduler and demand-paging memory manager';
pptx.title = 'CSOPESY - Multitasking OS';
pptx.company = 'Academic technical report';
pptx.lang = 'en-US';
pptx.theme = {
  headFontFace: 'Aileron', bodyFontFace: 'Work Sans', lang: 'en-US'
};
const W = 13.333, H = 7.5, TOTAL = 20;
// Palette: bold royal blue + warm light grey.
const C={bg:'1848B8',card:'0F3795',card2:'2A5BD0',white:'FFFFFF',muted:'D9E3FA',teal:'E4E2DD',blue:'AFC8FF',amber:'FFD25E',line:'5A80E0',gray:'C2D0F2',green:'A5F2C6',red:'FFAAB0',grey:'E4E2DD',ink:'0F2E7A'};
const HEAD='Aileron', BODY='Work Sans', MONO='Courier New';
const ST=pptx.ShapeType;
const tx=(s,t,x,y,w,h,o={})=>s.addText(t,{x,y,w,h,fontFace:BODY,fontSize:15,color:C.white,breakLine:false,margin:0,bold:false,fit:'shrink',...o});
const shape=(s,x,y,w,h,fill=C.card,r=0.17,line=C.card)=>s.addShape(r ? ST.roundRect : ST.rect,{x,y,w,h,rectRadius:r, radius:r,fill:{color:fill},line:{color:line,transparency:line===fill?100:0,width:0.8}});
const line=(s,x,y,w,h,color=C.line,width=1)=>s.addShape(ST.line,{x,y,w,h,line:{color,width}});
const chip=(s,t,x,y,w,fill=C.card2,color=C.teal)=>{shape(s,x,y,w,.32,fill,.12);tx(s,t,x+.12,y+.07,w-.24,.16,{fontSize:9.1,bold:true,color,align:'center'});};
const header=(s,kicker,title,n)=>{
  s.background={color:C.bg};
  tx(s,kicker.toUpperCase(),.62,.38,11,.21,{fontSize:10,bold:true,charSpacing:2.2,color:C.teal});
  tx(s,title,.62,.78,12.1,.66,{fontSize:34,bold:true,fontFace:HEAD});
  line(s,.62,1.54,12.07,0,C.line,1);
  tx(s,'CSOPESY  /  MO2 MULTITASKING OS',.62,7.17,7,.12,{fontSize:8.2,color:C.gray,charSpacing:1.1});
  tx(s,String(n).padStart(2,'0')+'  /  '+TOTAL,11.6,7.16,1.06,.15,{fontSize:9,color:C.gray,align:'right'});
};
const card=(s,x,y,w,h,title,body,accent=C.teal)=>{
 shape(s,x,y,w,h,C.card,.18);shape(s,x,y,.065,h,accent,0);tx(s,title,x+.27,y+.24,w-.54,.36,{fontSize:18,bold:true});
 tx(s,body,x+.27,y+.73,w-.54,h-.92,{fontSize:13,color:C.muted,breakLine:false,valign:'top'});
};
const mono=(s,t,x,y,w,h,sz=12)=>{
 shape(s,x,y,w,h,'0A2466',.18);
 tx(s,t,x+.24,y+.2,w-.47,h-.35,{fontFace:MONO,fontSize:sz,color:'EEF3FF',breakLine:false,valign:'top'});
};
const arrow=(s,x,y,w=.63,color=C.teal)=>{
  line(s,x,y,w,0,color,2.5);s.addShape(ST.chevron,{x:x+w-.12,y:y-.11,w:.23,h:.22,line:{color,transparency:100},fill:{color}});
};
const bulletText=(s,arr,x,y,w,step=.6,fontSize=15)=>arr.forEach((p,i)=>{
 shape(s,x,y+i*step+.08,.085,.085,C.teal);
 tx(s,p,x+.23,y+i*step,w-.26,.43,{fontSize,color:C.white});
});

// 1 Cover.
{
 const s=pptx.addSlide();s.background={color:C.grey};
 shape(s,10.9,.62,1.8,.5,C.bg,.25);tx(s,'MO2',10.9,.74,1.8,.26,{fontSize:13,bold:true,color:C.white,align:'center',charSpacing:2});
 tx(s,'MAJOR OUTPUT 02',.72,.72,9,.33,{fontSize:14,color:C.bg,bold:true,charSpacing:2});
 tx(s,'Multitasking\nOperating System',.68,1.55,11.9,2.6,{fontSize:76,bold:true,fontFace:HEAD,color:C.bg,breakLine:false,lineSpacingMultiple:.86});
 tx(s,'& demand-paging memory manager',.74,4.42,11,.5,{fontSize:26,color:C.ink,bold:true,fontFace:HEAD});
 tx(s,'C++17  ·  FCFS / ROUND ROBIN  ·  PAGING + BACKING STORE  ·  READ / WRITE',.75,5.1,11.6,.34,{fontSize:13,color:C.ink,charSpacing:.6});
 shape(s,.74,5.72,4.5,.46,C.bg,.23);tx(s,'IMPLEMENTATION & TECHNICAL REPORT',.74,5.84,4.5,.22,{fontSize:11,bold:true,color:C.white,align:'center',charSpacing:1});
 tx(s,'Group 6  ·  CSOPESY S03  ·  Bowen Li, John Albert Teoxon, Kane Joshua Ibañez, Matthew Drew Fabregas',.75,6.62,11.8,.3,{fontSize:13,color:C.ink,bold:true});
}
// 2 Scope.
{
 const s=pptx.addSlide();header(s,'Scope','What MO2 adds on top of MO1',2);
 card(s,.63,1.88,3.9,4.49,'Kept from MO1',
  'initialize gate · exit\nscreen -s / -r / -ls\nscheduler-start / -stop\nreport-util → csopesy-log.txt\nFCFS and Round Robin\n1–128 virtual cores, 20 ms tick\nSLEEP, FOR, delays-per-exec',C.gray);
 card(s,4.72,1.88,3.9,4.49,'New commands',
  'screen -s <name> <mem>\nscreen -c <name> [mem] "<instr>"\nprocess-smi (summary)\nvmstat (detailed)\nscreen -r reports access violations\nREAD var 0xADDR\nWRITE 0xADDR value',C.teal);
 card(s,8.81,1.88,3.9,4.49,'Memory manager',
  'Fixed physical memory in frames\nPer-process virtual address space\n64-byte symbol table, 32 variables\nDemand paging, page faults\nFIFO page replacement\ncsopesy-backing-store.txt',C.blue);
 tx(s,'Four new config keys: max-overall-mem, mem-per-frame, min-mem-per-proc, max-mem-per-proc (powers of 2 in [64, 65536]).',.71,6.57,11.8,.28,{fontSize:12,color:C.muted,italic:true});
}
// 3 Architecture.
{
 const s=pptx.addSlide();header(s,'Design','Architecture',3);
 const boxes=[
  {x:.8,t:'TERMINAL CLI',b:'main.cpp'},
  {x:4.01,t:'COMMAND PARSER',b:'menu · screen · screen -c'},
  {x:7.22,t:'SCHEDULER',b:'scheduler.cpp · ticks'},
  {x:10.43,t:'MEMORY MANAGER',b:'memory.cpp · paging'}
 ];
 boxes.forEach((b,i)=>{shape(s,b.x,2.0,2.52,1.29,C.card,.13);tx(s,b.t,b.x+.16,2.35,2.2,.26,{fontSize:15.6,bold:true,color:i>=2?C.teal:C.white,align:'center'});tx(s,b.b,b.x+.15,2.82,2.22,.24,{fontSize:11,color:C.muted,align:'center'});if(i<3) arrow(s,b.x+2.56,2.64,.6)});
 shape(s,.8,4.0,5.6,1.5,C.card2,.16);
 tx(s,'BACKGROUND SIMULATION THREAD',1.0,4.25,5.2,.26,{fontSize:16,bold:true,align:'center',color:C.teal});
 tx(s,'One worker advances the virtual CPU every 20 ms. All shared state is guarded by one mutex, so the CLI never sees a half-finished tick.',1.05,4.7,5.1,.65,{fontSize:12,color:C.muted,align:'center'});
 shape(s,7.22,4.0,2.52,1.5,C.card,.14,C.blue);
 tx(s,'PHYSICAL MEMORY',7.3,4.3,2.36,.25,{fontSize:13,bold:true,align:'center',color:C.blue});
 tx(s,'byte array split into frames',7.3,4.75,2.36,.4,{fontSize:11,color:C.muted,align:'center'});
 shape(s,10.43,4.0,2.52,1.5,C.card,.14,C.amber);
 tx(s,'BACKING STORE',10.5,4.3,2.38,.25,{fontSize:13,bold:true,align:'center',color:C.amber});
 tx(s,'csopesy-backing-store.txt',10.5,4.75,2.38,.4,{fontSize:11,color:C.muted,align:'center'});
 line(s,11.69,3.33,0,.67,C.teal,2);line(s,8.48,3.33,0,.67,C.teal,2);line(s,11.0,3.33,-1.9,.67,C.teal,1.2);
 tx(s,'Frames are only touched while a process runs on a core, so paging always happens inside a scheduler tick.',1.06,6.1,11.3,.5,{fontSize:14,color:C.muted,align:'center'});
}
// 4 Command recognition.
{
 const s=pptx.addSlide();header(s,'Command recognition','Two modes, one parser',4);
 mono(s,'root:\\> initialize\nInitialized 4 CPU(s), round robin scheduler.\nMemory: 1024 bytes, 64-byte frames (16 frames)\nroot:\\> screen -s alpha 100\ninvalid memory allocation\nroot:\\> screen -c p2 4096 "DECLARE varA 10;\n   DECLARE varB 5; ADD varA varA varB;\n   WRITE 0x500 varA; READ varC 0x500;\n   PRINT(\\"Result: \\" + varC)"\nscreen:p2> process-smi\n(...) Core: 0 "Result: 15"\nFinished!\nscreen:p2> exit',.67,1.91,7.0,4.97,12.5);
 card(s,7.92,1.93,4.73,2.3,'Main menu','Line read with getline, split into tokens. Before initialize only initialize/exit work. <mem> must be a power of 2 in [64, 65536]; screen -c without it uses 65536.',C.teal);
 card(s,7.92,4.4,4.73,2.45,'screen -c parser','The rest of the line is unquoted (\\" → "), split on ";" outside quotes and brackets, and each item is parsed. 1–50 items, otherwise "invalid command".',C.amber);
}
// 5 Instruction set.
{
 const s=pptx.addSlide();header(s,'Interpreter','Instruction set',5);
 const rows=[
 ['DECLARE','DECLARE var value  —  writes a uint16 into the symbol table'],
 ['ADD / SUBTRACT','target = op1 ± op2, clamped to 0..65535'],
 ['READ','READ var 0xADDR  —  loads the uint16 at ADDR (0 if never written)'],
 ['WRITE','WRITE 0xADDR value  —  stores a uint16 at ADDR'],
 ['PRINT','PRINT("text" + var)  —  PRINT() logs "Hello world from <name>!"'],
 ['SLEEP','Releases the core for X ticks'],
 ['FOR','FOR([instr; ...], n)  —  nested loops run in place with a small stack']
 ];
 rows.forEach((row,i)=>{const yy=1.9+i*.66;shape(s,.75,yy,11.8,.56,i%2?C.card2:C.card,.1);tx(s,row[0],1.02,yy+.16,2.4,.25,{fontSize:14,bold:true,color:C.teal});tx(s,row[1],3.5,yy+.15,8.6,.27,{fontSize:13,color:C.white});});
 tx(s,'scheduler-start programs include READ/WRITE and are generated lazily, one item at a time.',1.0,6.62,11.3,.4,{fontSize:12.5,color:C.muted,italic:true});
}
// 6 Process representation.
{
 const s=pptx.addSlide();header(s,'Process model','Process representation & states',6);
 const fields=[['Identity','Name, PID, creation time'],['Program','Instruction tree + cursor stack, pc / total'],['Scheduling','Status, core, time slice, delay, wake tick'],['Memory','Size M, page table (page → frame), faults'],['Symbols','name → slot (max 32) in the 64-byte table'],['Exit','Finish time, violation address, final vars']];
 fields.forEach((row,i)=>{shape(s,.73,1.86+i*.76,5.6,.62,i%2?C.card2:C.card,.11);tx(s,row[0],.95,2.04+i*.76,1.4,.23,{fontSize:13,color:C.teal,bold:true});tx(s,row[1],2.35,2.04+i*.76,3.85,.25,{fontSize:12,color:C.white});});
 const nodes=[{t:'READY',x:7.2,y:2.0,c:C.blue},{t:'RUNNING',x:10.3,y:2.0,c:C.teal},{t:'SLEEPING',x:7.2,y:4.25,c:C.amber},{t:'FINISHED',x:10.3,y:4.25,c:C.green},{t:'CRASHED',x:10.3,y:5.75,c:C.red}];
 nodes.forEach(n=>{shape(s,n.x,n.y,2.07,.7,C.card,.15,n.c);tx(s,n.t,n.x,n.y+.22,2.07,.23,{fontSize:14,bold:true,align:'center',color:n.c});});
 arrow(s,9.3,2.35,.95,C.blue);
 line(s,11.33,2.72,0,1.53,C.teal,2.2);tx(s,'complete',11.45,3.3,1.3,.22,{fontSize:11,color:C.muted});
 line(s,10.3,2.72,-1.0,1.53,C.amber,2.2);tx(s,'SLEEP(X)',9.0,3.38,1.2,.25,{fontSize:11,color:C.amber});
 line(s,7.6,4.25,0,-1.53,C.blue,2.2);tx(s,'wake',6.85,3.3,.8,.25,{fontSize:11,color:C.muted});
 line(s,12.45,2.72,0,3.38,C.red,2.2);tx(s,'invalid\naddress',12.55,4.9,.8,.5,{fontSize:10,color:C.red});
 tx(s,'RR quantum expiry: RUNNING → READY.  Finishing or crashing frees all frames and backing-store pages.',6.7,6.62,6.0,.4,{fontSize:11.5,color:C.muted});
}
// 7 Memory addressing.
{
 const s=pptx.addSlide();header(s,'Memory representation','Process address space',7);
 tx(s,'Example: screen -s demo 256   with mem-per-frame 64   →   4 pages',.75,1.85,11.8,.3,{fontSize:15,bold:true,color:C.white});
 const x0=.75,y0=2.45,wTot=11.8,pages=4,pw=wTot/pages;
 for(let i=0;i<pages;i++){
   const fill=i===0?C.blue:C.card2;
   shape(s,x0+i*pw+.03,y0,pw-.06,1.0,fill,.06);
   tx(s,i===0?'PAGE 0 · SYMBOL TABLE':'PAGE '+i,x0+i*pw,y0+.2,pw,.25,{fontSize:13,bold:true,align:'center',color:i===0?C.bg:C.white});
   tx(s,'0x'+(i*64).toString(16).toUpperCase()+' – 0x'+(i*64+63).toString(16).toUpperCase(),x0+i*pw,y0+.58,pw,.22,{fontSize:11,align:'center',color:i===0?C.bg:C.muted});
 }
 tx(s,'Free for READ / WRITE',x0+pw,y0+1.08,pw*3,.25,{fontSize:12,color:C.muted,align:'center'});
 const slots=['varA','varB','varC','…'];
 slots.forEach((v,i)=>{shape(s,x0+i*.72,3.95,.66,.5,C.card,.06,C.blue);tx(s,v,x0+i*.72,4.1,.66,.2,{fontSize:10,align:'center',color:C.blue});tx(s,'0x'+(i*2).toString(16),x0+i*.72,4.5,.66,.2,{fontSize:9,align:'center',color:C.gray});});
 tx(s,'slot i → address 2·i (little-endian uint16)',3.75,4.1,4.0,.25,{fontSize:12,color:C.muted});
 card(s,.75,5.0,5.75,1.75,'Symbol table','Fixed 64 bytes = 32 uint16 variables. A declaration that would be the 33rd variable is ignored. Variables stay in memory until the process ends.',C.blue);
 card(s,6.8,5.0,5.75,1.75,'Access violation','A uint16 at A uses bytes A and A+1. If A + 1 ≥ M the process is shut down; the time and address are kept for screen -r.',C.red);
}
// 8 Address translation.
{
 const s=pptx.addSlide();header(s,'Memory addressing','From emulated address to physical byte',8);
 const steps=[['VIRTUAL ADDRESS','A = 0x500 (1280)'],['PAGE / OFFSET','page = A / 64 = 20\noffset = A % 64 = 0'],['PAGE TABLE','pageTable[20] = 7\n(−1 = page fault)'],['PHYSICAL BYTE','physical[7·64 + 0]']];
 steps.forEach((st,i)=>{const x=.75+i*3.1;shape(s,x,2.1,2.7,1.9,C.card,.14,i===2?C.teal:C.card);tx(s,st[0],x+.15,2.3,2.4,.25,{fontSize:13.5,bold:true,color:C.teal,align:'center'});tx(s,st[1],x+.15,2.85,2.4,.9,{fontSize:13,color:C.white,align:'center',fontFace:'Liberation Mono'});if(i<3) arrow(s,x+2.74,3.05,.32);});
 card(s,.75,4.45,5.75,2.3,'Physical memory','One byte array of max-overall-mem bytes, allocated at initialize. Frames = max-overall-mem / mem-per-frame, shared by every process. Each frame records its owner, page number and load order.',C.blue);
 card(s,6.8,4.45,5.75,2.3,'Emulated, not 1:1','Addresses only exist inside the emulator. Every variable access and every READ/WRITE goes through readByte/writeByte, which translate the address and fault in pages when needed.',C.amber);
}
// 9 Scheduler + tick.
{
 const s=pptx.addSlide();header(s,'Scheduler implementation','What happens during each CPU tick?',9);
 const steps=[['01','GENERATE','scheduler-start adds p1, p2 … every batch-process-freq ticks'],['02','WAKE','Sleepers whose wake tick passed go back to READY'],['03','DISPATCH','Free cores take the next READY process (FIFO queue)'],['04','EXECUTE','Fetch next leaf instruction, or busy-wait a delay tick'],['05','PAGE FAULTS','Pages fault in during the instruction, before it completes'],['06','REQUEUE','Finish, crash, sleep or RR preempt; flush backing store']];
 steps.forEach((it,i)=>{
   const col=i%3,row=Math.floor(i/3),x=.72+col*4.19,y=1.97+row*2.16;
   shape(s,x,y,3.88,1.76,C.card,.15,i===4?C.teal:C.card);
   tx(s,it[0],x+.19,y+.23,.58,.38,{fontSize:25,bold:true,color:C.teal});
   tx(s,it[1],x+.84,y+.26,2.76,.28,{fontSize:17,bold:true});
   tx(s,it[2],x+.27,y+.87,3.34,.67,{fontSize:12.5,color:C.muted});
 });
 chip(s,'FCFS: keep the core until finish / sleep / crash     RR: preempt after quantum-cycles ticks',2.4,6.54,8.5,C.card2,C.blue);
}
// 10 Demand paging.
{
 const s=pptx.addSlide();header(s,'Memory management','Demand paging & FIFO replacement',10);
 const flow=[['ACCESS','byte at address A',C.white],['RESIDENT?','pageTable[p] ≥ 0',C.blue],['PAGE FAULT','free frame?',C.amber],['EVICT','oldest frame (FIFO) → backing store',C.red],['PAGE IN','copy from store or zero-fill',C.green]];
 flow.forEach((f,i)=>{const x=.72+i*2.5;shape(s,x,2.0,2.15,1.45,C.card,.14,f[2]);tx(s,f[0],x+.1,2.2,1.95,.25,{fontSize:14,bold:true,align:'center',color:f[2]});tx(s,f[1],x+.12,2.62,1.91,.6,{fontSize:11.5,color:C.muted,align:'center'});if(i<4) arrow(s,x+2.18,2.72,.28);});
 tx(s,'yes → use frame',2.9,3.55,2.2,.22,{fontSize:11,color:C.blue});
 tx(s,'none free → evict',5.4,3.55,2.2,.22,{fontSize:11,color:C.amber});
 card(s,.72,4.15,3.85,2.65,'On demand','No frames at creation. Pages load only when an instruction touches them on a CPU core. num paged in counts every load.',C.teal);
 card(s,4.74,4.15,3.85,2.65,'Victim choice','FIFO: the oldest frame not held by a process running on another core. Its page goes to the backing store (num paged out).',C.red);
 card(s,8.76,4.15,3.85,2.65,'Always progresses','Faults are serviced inside the tick, then the instruction completes. If running processes hold every frame, the faulting process waits in READY.',C.green);
}
// 11 Backing store.
{
 const s=pptx.addSlide();header(s,'Memory management','Backing store operation',11);
 mono(s,'CSOPESY BACKING STORE\nCPU tick: 750\nPage size: 64 bytes\nPages stored: 552\nPaged in: 986   Paged out: 730\n=====================================\n[p1 | PID 1 | page 0 | 0x0 - 0x3F]\n  0x0000: 4A 01 44 3A 48 01 00 00 ...\n[p1 | PID 1 | page 24 | 0x600 - 0x63F]\n  (all zero)',.67,1.91,6.6,4.97,12.5);
 card(s,7.5,1.93,5.15,1.55,'Page-out','An evicted page is copied with its owner and page number, and the file is marked dirty.',C.amber);
 card(s,7.5,3.63,5.15,1.55,'Page-in','A faulting page that was evicted earlier comes back from the store and leaves it.',C.green);
 card(s,7.5,5.33,5.15,1.55,'Always readable','csopesy-backing-store.txt is rewritten whenever it changes (at most every 100 ms) and on exit.',C.blue);
}
// 12 Visualization.
{
 const s=pptx.addSlide();header(s,'Memory visualization','process-smi & vmstat',12);
 mono(s,'root:\\> process-smi\n| PROCESS-SMI V01.00 Driver Version: 01.00 |\nCPU-Util: 100%\nMemory Usage: 1024B / 1024B\nMemory Util: 100%\nPages paged in: 36\nPages paged out: 3\n==========================================\nRunning processes and memory usage:\np3   SLEEPING   128B  (of 1024B)\np4   RUNNING    256B  (of 256B)\np5   RUNNING    384B  (of 1024B)\np6   RUNNING    128B  (of 256B)',.67,1.91,6.0,4.55,11.5);
 mono(s,'root:\\> vmstat\n   1024 B total memory\n   1024 B used memory\n      0 B free memory\n     16 total frames\n      4 active processes (running)\n      1 inactive processes\n    355 idle cpu ticks\n    269 active cpu ticks\n    624 total cpu ticks\n     36 num paged in\n      3 num paged out',6.85,1.91,5.8,4.55,11.5);
 chip(s,'Real output from config-demo.txt (1024 B, 64 B frames). Used memory = frames in use × frame size.',2.6,6.62,8.1,C.card2,C.muted);
}
// ---- Added slides: design decisions, worked example, measured test runs, limitations ----
const IMG=n=>require('path').join(__dirname,'..','report_images',n);
// Screenshot panel that keeps the picture's aspect ratio inside a box.
const shot=(s,file,pw,ph,x,y,w,h)=>{
 shape(s,x,y,w,h,'0A2466',.14);
 const pad=.14, bw=w-2*pad, bh=h-2*pad, r=Math.min(bw/pw,bh/ph), iw=pw*r, ih=ph*r;
 s.addImage({path:IMG(file),x:x+pad+(bw-iw)/2,y:y+pad+(bh-ih)/2,w:iw,h:ih});
};
const testSlide=(n,title,cfg,shots,observed,why)=>{
 const s=pptx.addSlide();header(s,'Measured test run',title,n);
 shots(s);
 shape(s,7.62,1.8,5.07,1.5,'0A2466',.14);
 tx(s,cfg,7.84,1.93,4.65,1.24,{fontFace:MONO,fontSize:10.5,color:'EEF3FF',breakLine:false,valign:'top'});
 card(s,7.62,3.44,5.07,1.62,'What we measured',observed,C.amber);
 card(s,7.62,5.2,5.07,1.72,'Why it behaves this way',why,C.green);
 return s;
};

// 13 Design decisions.
{
 const s=pptx.addSlide();header(s,'Design decisions','What we chose, and what it cost us',13);
 const rows=[
  ['FIFO page replacement','Simple and predictable: the frame loaded first is evicted first. Cost: it can evict a page that is still in use, so page-ins are higher than LRU would give.'],
  ['Faults serviced inside the tick','A fault loads the page and the instruction then completes in the same tick. The instruction never runs without its page, and nothing has to be rolled back.'],
  ['Running processes keep their frames','A frame owned by a process executing on another core is never the victim. Cost: a process with no frame may wait in READY while cores sit idle.'],
  ['One mutex for all shared state','The tick thread and the CLI take the same lock, so reports are always consistent. Cost: long reports briefly pause the tick.'],
  ['Programs generated lazily','scheduler-start builds one instruction at a time, so a process with 2^32 instructions uses almost no host memory.']];
 rows.forEach((r,i)=>{
  const y=1.82+i*1.0;
  shape(s,.62,y,12.07,.88,i%2?C.card2:C.card,.12);
  tx(s,r[0],.86,y+.14,3.6,.6,{fontSize:15,bold:true,valign:'middle'});
  tx(s,r[1],4.55,y+.1,7.95,.68,{fontSize:12.5,color:C.muted,valign:'middle'});
 });
}
// 14 Worked example.
{
 const s=pptx.addSlide();header(s,'Worked example','faulty_process with one 256-byte frame',14);
 mono(s,'screen -c faulty_process "DECLARE varA 10;\n  DECLARE varB 5; ADD varA varA varB;\n  WRITE 0x500 varA; READ varC 0x500;\n  PRINT(\\"Variable A: \\" + varA);\n  PRINT(\\"Result: \\" + varC)"\n\nframe size 256  ->  0x500 is page 5\nsymbol table (varA, varB, varC) is page 0',.62,1.8,5.6,3.05,11.5);
 card(s,.62,5.0,5.6,1.92,'Result','3 page faults for 7 instructions. Output: "Variable A: 15" and "Result: 15". The values survive two trips through the backing store.',C.green);
 const steps=[
  ['DECLARE varA, varB; ADD','Fault 1: page 0 (symbol table) is loaded into the only frame. varA = 15.'],
  ['WRITE 0x500 varA','Reads varA from page 0, then needs page 5. Fault 2: page 0 goes to the backing store, page 5 is loaded, 15 is written.'],
  ['READ varC 0x500','Reads 15 from page 5, then must store varC in page 0. Fault 3: page 5 is paged out, page 0 comes back from the backing store.'],
  ['PRINT varA, PRINT varC','Page 0 is resident, so both prints run with no fault.']];
 steps.forEach((r,i)=>{
  const y=1.8+i*1.3;
  shape(s,6.45,y,6.24,1.16,i%2?C.card2:C.card,.12);
  tx(s,String(i+1),6.65,y+.2,.5,.7,{fontSize:26,bold:true,color:C.amber,valign:'middle',fontFace:HEAD});
  tx(s,r[0],7.2,y+.12,5.3,.3,{fontSize:13,bold:true,fontFace:MONO});
  tx(s,r[1],7.2,y+.46,5.3,.62,{fontSize:12,color:C.muted,valign:'top'});
 });
}
// 15 Test 1.
testSlide(15,'Two processes, memory for one',
 'num-cpu 2          scheduler "fcfs"\nmin-ins 4000       max-ins 4000\nmax-overall-mem 512\nmem-per-frame 256   (2 frames)\nmem-per-proc 512    (2 pages each)',
 s=>shot(s,'test1_two_processes.png',800,706,.62,1.8,6.78,5.12),
 'Both run: p1 at 776 / 4000 and p2 at 213 / 4000. Memory 512B / 512B. 146 pages paged in, 144 paged out by tick 1137.',
 'Each process needs 2 pages but holds only 1 frame while the other is on a core, so moving between its symbol table and its upper page swaps its own page out every time.');
// 16 Test 2.
testSlide(16,'Sixteen cores, a single frame',
 'num-cpu 16         scheduler "rr"\nquantum-cycles 5   delay-per-exec 1\nmax-overall-mem 32768\nmem-per-frame 32768 (1 frame)\nmem-per-proc 32768',
 s=>{shot(s,'test2_screen_ls.png',903,612,.62,1.8,6.78,2.66);shot(s,'test2_vmstat.png',570,478,.62,4.56,6.78,2.36);},
 'CPU utilization 12.5%, 14 of 16 cores idle. vmstat: 32768 used, 0 free, 1 active process, 2323 waiting, 591 paged in, 590 paged out.',
 'The process holding the only frame keeps it while it runs. The other cores have work queued but no frame to load a page into, so they stay idle until the quantum ends.');
// 17 Test 3.
testSlide(17,'User program that page-faults',
 'num-cpu 1          scheduler "rr"\nquantum-cycles 10\nmax-overall-mem 256\nmem-per-frame 256   (1 frame)\nscreen -c faulty_process "..."',
 s=>shot(s,'test3_faulty_process.png',697,324,.62,1.8,6.78,5.12),
 'screen -ls lists faulty_process as Finished 7 / 7. screen -r prints "Variable A: 15" and "Result: 15", with 3 page faults.',
 'Without a size the process gets a 65536-byte space, so 0x500 is valid but not resident. Each fault swaps the single frame between page 0 and page 5 (previous slide).');
// 18 Test 4.
testSlide(18,'Stress test: 32 cores, 64 frames',
 'num-cpu 32         scheduler "fcfs"\nmin-ins 100        max-ins 100\nmax-overall-mem 4096\nmem-per-frame 64    (64 frames)\nmem-per-proc 512    (8 pages each)',
 s=>shot(s,'test4_stress.png',923,621,.62,1.8,6.78,5.12),
 'No deadlock after 2,400 ticks. 4096 used, 0 free. 27 running, 217 finished. 14,955 paged in, 14,387 paged out, 5,162 pages in the backing store.',
 '32 running processes of 8 pages each want 256 frames and there are 64. Every process always keeps or can reclaim one frame, so each one keeps advancing and finishes.');
// 19 Limitations.
{
 const s=pptx.addSlide();header(s,'Honest assessment','Known limitations',19);
 card(s,.62,1.82,5.93,2.42,'Replacement policy','FIFO ignores how recently a page was used. In the two-process test this shows up as about one page-out per page-in. An LRU or clock policy would lower that number.',C.red);
 card(s,6.76,1.82,5.93,2.42,'Idle cores under memory pressure','Because running processes keep their frames, a process with no frame waits even when cores are free. This matches the expected output of the single-frame test, but lowers CPU utilization.',C.amber);
 card(s,.62,4.42,5.93,2.42,'Backing store format','Pages are kept in host memory and mirrored to csopesy-backing-store.txt at most every 100 ms. The file is for inspection; it is not read back after a restart.',C.blue);
 card(s,6.76,4.42,5.93,2.42,'Symbol table is not protected','READ and WRITE may target addresses 0x00 to 0x3F, so a user program can overwrite its own variables. The specification does not forbid this, and we left it allowed.',C.green);
}
// 20 QA and submission.
{
 const s=pptx.addSlide();header(s,'Verification','Tests and submission package',20);
 card(s,.72,1.91,5.95,4.6,'Verified test coverage',
  'Config incl. memory keys and 2^32 limits\nSpec screen -c example → "Result: 15"\nAccess violation and screen -r message\nUninitialized READ = 0, 32-variable limit\nEviction with 2 frames and 1 frame\nBacking-store file, FCFS, RR, SLEEP, delays\nAddressSanitizer + ThreadSanitizer clean',C.green);
 card(s,6.88,1.91,5.75,4.6,'Submission checklist',
  'SOURCE  ·  src/, tests/, CMake and scripts\nREADME  ·  build/run steps + entry point\nPPT  ·  this technical report\nMP4  ·  record the actual quiz cases',C.amber);
 tx(s,'Automated tests and the demo transcript support the report. They do not replace the MP4 evidence for the quiz.',.92,6.64,11.5,.42,{fontSize:12,color:C.muted,align:'center'});
}

pptx.writeFile({fileName:require('path').join(__dirname,'..','Technical_Report.pptx')});
