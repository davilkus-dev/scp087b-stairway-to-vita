export const meta = {
  name: 'mp-bug-sweep',
  description: 'Sweep the original multiplayer code for unintended bugs from several angles, then verify each',
  phases: [{ title: 'Find' }, { title: 'Verify' }],
}
const S='/tmp/claude-0/s/310871910846/scratchpad'
const BUGS={type:'object',properties:{bugs:{type:'array',items:{type:'object',properties:{
 where:{type:'string',description:'file.bb:line(s)'},title:{type:'string'},what:{type:'string',description:'what the code does, exact mechanism'},intended:{type:'string'},effect:{type:'string',description:'what players notice, in which situation'},side:{type:'string',enum:['server','client','both','shared']},fix:{type:'string',description:'smallest repair in our code'},safe_with_original_server:{type:'string',description:'yes/no/partly + why, when our CLIENT has the repair'},safe_with_original_client:{type:'string',description:'yes/no/partly + why, when our HOST has the repair'}},required:['where','title','what','intended','effect','side','fix','safe_with_original_server','safe_with_original_client']}}},required:['bugs']}
const COMMON=`Read-only task in /home/user/scp087b-stairway-to-vita (do not edit or commit anything). UTF-8 copies of the original Blitz3D sources with original line numbers: ${S}/server.bb (2177 lines, multiplayer) and ${S}/game.bb. Blitz3D engine source for exact command behaviour: reference/blitz3d. We rebuild this multiplayer in a new port and want a list of UNINTENDED bugs of the original (typo'd variable, wrong index, missing check, wrong player affected, lost message, index out of range, leak, crash, desynchronisation). Not deliberate quirks, not style. Already listed (do not repeat): OB-001..OB-059 in docs/ORIGINAL_BUGS.md (read it), including OB-008, 009, 010. Remember Blitz rules: undeclared variables are new locals, 0; And/Or do not short-circuit; reading a field of a Null object is a runtime error in debug and memory access violation in release; reading past the end of a UDP message gives 0. For every bug give exact lines and prove the mechanism from the code. Finish within about 8 minutes.`
const LENSES=[
 'joining, slots, handshake, disconnect, kick, timeout (server.bb 100-460, 700-870, all kick/timeout/disconnect code): wrong indexes, slot 32, stale ids, duplicate joins, ghosts, leaks, Null access.',
 'the server half of UpdateServer after joining (server.bb 560-1335): reading and writing player state, DirList, broadcast, acks, wrong player variable (PlayerID vs TempID vs i), chat ids, floor actions.',
 'the client half (server.bb 1335-2177): reading order versus the writing order of the server byte by byte, prediction and reconciliation, wrap of message ids, names, timers, chat UI, admin and spook menu.',
 'the multiplayer branches of game.bb (grep PlayState, Players(, PlayingAs, Rights, Act, hit_friendly, hit_invisible, KillTimer): deaths, respawn, events started on one side only, enemies, floors, texts, endings.',
 'security and robustness: what a malicious or broken peer can do (rights checks missing, out of range ids and floors, huge strings, spoofed address, amplification) and what loss, duplicates and reordering of UDP messages break in the protocol.',
 'undeclared or misspelled variables: list every identifier used in server.bb and in multiplayer branches of game.bb, and check each is declared (Global/Local/Const/Field/param) in the scope where it is used; report each undeclared use that changes behaviour. Do it mechanically with a script in '+S+', then read each hit.',
 'spooks, visibility, playing as a monster, rights, scoring counters, stamina, speeds, flying, sounds, animations of remote players: wrong maths, wrong units (ms vs ticks), wrong comparisons, frame rate dependence, operator precedence.',
]
phase('Find')
const f=(await parallel(LENSES.map((l,i)=>()=>agent(COMMON+'\n\nYOUR ANGLE: '+l,{label:'find:'+i,phase:'Find',schema:BUGS,effort:'high'})))).filter(Boolean).flatMap(x=>x.bugs)
log(f.length+' raw findings')
phase('Verify')
const M={type:'object',properties:{bugs:BUGS.properties.bugs},required:['bugs']}
const merged=await agent(COMMON.replace('Finish within about 8 minutes.','')+`\n\nMerge these raw findings of seven reviewers: join duplicates (same root cause), keep the best mechanism text, order by importance (crash / wrong player / desync first). Drop nothing that is distinct. FINDINGS:\n`+JSON.stringify(f),{label:'merge',phase:'Verify',schema:M,effort:'medium'})
const b=(merged?merged.bugs:f).map((x,i)=>({n:i,...x}))
const V={type:'object',properties:{verdicts:{type:'array',items:{type:'object',properties:{n:{type:'integer'},real:{type:'boolean'},unintended:{type:'boolean'},correction:{type:'string',description:'corrected mechanism/effect/compatibility, or empty'}},required:['n','real','unintended','correction']}}},required:['verdicts']}
const N=6
const parts=Array.from({length:N},(_,i)=>b.filter(x=>x.n%N===i)).filter(p=>p.length)
const vs=(await parallel(parts.map((p,i)=>()=>agent(COMMON.replace('Finish within about 8 minutes.','')+`\n\nTry to REFUTE each of these claimed bugs by reading the exact lines. real=false when the mechanism does not happen; unintended=false when it is clearly a design choice. Check also both compatibility verdicts (our client with the repair on an original server; our host with the repair and an original client). BUGS:\n`+JSON.stringify(p),{label:'verify:'+i,phase:'Verify',schema:V,effort:'high'})))).filter(Boolean).flatMap(x=>x.verdicts)
return b.map(x=>({...x,verdict:vs.find(v=>v.n===x.n)||null}))
