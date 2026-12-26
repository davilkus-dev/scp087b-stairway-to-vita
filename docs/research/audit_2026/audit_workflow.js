export const meta = {
  name: 'audit-readers',
  description: 'Line-by-line audit of the Vita port against the Blitz3D original, each finding attacked by two skeptics',
  phases: [{ title: 'Read', detail: 'one reader per range or theme' }, { title: 'Refute', detail: 'two skeptics per batch of findings' }],
}
const S = '/tmp/claude-0/s/294086078472/scratchpad'
const READ = {type:'object',required:['coverage','findings','checked','not_checked'],properties:{
 coverage:{type:'array',items:{type:'object',required:['lines','verdict','port','note'],properties:{lines:{type:'string',description:'file:from-to, consecutive, no gaps'},verdict:{type:'string',enum:['same','deliberate','finding','dead','multiplayer']},port:{type:'string',description:'src file:lines'},note:{type:'string',description:'D-/OB- numbers for deliberate, finding ids, or a few words'}}}},
 findings:{type:'array',items:{type:'object',required:['id','title','kind','gameplay_visible','original','port','explanation','trigger','proposed_fix','confidence'],properties:{id:{type:'string'},title:{type:'string'},kind:{type:'string',enum:['port_mistake','original_bug','decision_mismatch','unclear','docs_only']},gameplay_visible:{type:'string',enum:['yes','rare','no']},original:{type:'string',description:'file:line and exact text'},port:{type:'string',description:'file:line and exact text'},explanation:{type:'string'},trigger:{type:'string',description:'concrete state that shows the difference'},proposed_fix:{type:'string'},confidence:{type:'string',enum:['high','medium','low']}}}},
 checked:{type:'array',items:{type:'string'}},not_checked:{type:'array',items:{type:'string'}}}}
const VERD = {type:'object',required:['verdicts'],properties:{verdicts:{type:'array',items:{type:'object',required:['id','verdict','evidence','corrected_claim','consequence','fix_advice'],properties:{id:{type:'string'},verdict:{type:'string',enum:['confirmed','partly','refuted','unclear']},evidence:{type:'string'},corrected_claim:{type:'string'},consequence:{type:'string'},fix_advice:{type:'string'}}}}}}
const COMMON = `You audit a finished PS Vita port (C++17) of a Blitz3D game against the original source. Repository: /home/user/scp087b-stairway-to-vita (you may read everything; you must NOT edit, create or delete any file in it, no git commands that change state, no builds of the whole project; scratch files only in a new folder of your own under ${S}/work/). The original as clean UTF-8 with original line numbers: ${S}/bb/game.bb, server.bb, dreamfilter.bb, bumpmapping.bb. Port logic: src/game/ (events in src/game/events/), engine: src/engine/, primitives: src/core/. Blitz3D engine and compiler source: reference/blitz3d/. Skip docs/ files longer than you need: use docs/SOURCE_MAP.md to find the port of a line, grep docs/DECISIONS.md for a "### D-xxx" entry, docs/ORIGINAL_BUGS.md for OB numbers, docs/PORTING_GUIDE.md section 2 and 2b for Blitz semantics, docs/BLITZ_RUNTIME_AUDIT.md for what an earlier engine audit proved, docs/research/BALANCE.md for the rebalance.
KEY FACTS. Blitz And/Or are bitwise and evaluate both sides; float to int rounds to nearest even; int / by a constant power of two rounds down; all math is 32-bit float stored per variable; For bounds are re-evaluated each pass; sibling operands of a call may run right first (tests/bb_interp.py models it); an undeclared variable is a new local 0; Rand(n)=Rand(n,1). Solo play only: multiplayer branches (PlayState<>GAME_SOLO) are not ported (D-104).
DELIBERATE differences are not findings: anything marked DEVIATION(D-xxx) or ORIGINAL-BUG(OB-xxx) whose entry really says it; the repaired bugs; the rebalance D-195 (src/game/balance.h: kClassicBalance must equal the original after the listed repairs, kRebalancedBalance is the default). BUT a mark whose code does more, less or other than its entry says IS a finding (decision_mismatch). Presentation may differ where the player would not notice (D-126); logic may not.
Be exact: read the real lines on both sides, compare every number, sign, comparison operator, order of statements, count and order of Rand/Rnd draws, sound (which, 2D or 3D, volume, emitter), animation range and speed, timers (off by one), resets. Do not trust comments in the port, tests or docs: they may repeat a mistake. Do not report style, speed, or missing multiplayer. An empty findings list is a good answer if it is true; a guess dressed as a fact is not.`
const items = args.items
const results = await pipeline(items,
  it => agent(`${COMMON}

YOUR PART (${it.id}): ${it.task}
Return: coverage = the line ranges you own, consecutive and complete, each with one verdict (for a theme rather than a range, list the sites you compared); findings with ids "${it.id}-1", "${it.id}-2", ...; checked = the notable things you compared and found equal (short); not_checked = honestly what you did not settle.`, {label:`read:${it.id}`, phase:'Read', schema:READ, effort: it.effort || 'high'}),
  (r, it) => {
    if (!r) return {id: it.id, dead: true}
    if (!r.findings.length) return {id: it.id, read: r, verdicts: []}
    const lens = [
      ['source', 'LENS: the text itself. Re-read the original lines, the port lines, the Blitz3D compiler/runtime source and the decision entry from scratch. Is the claimed difference really there, or did the reader misread, miss a mark, miss code elsewhere in the port that does the same, or misunderstand Blitz?'],
      ['effect', 'LENS: does it matter and can it happen. Trace the callers and the state: can the claimed situation occur in a solo run on the Vita port, in the classic and in the rebalanced balance? What would the player see or hear? Would the proposed fix break something else (an earlier repair once made an event impassable), change the random number sequence, or contradict a decision? Where practical, reproduce with a small host program or tests/bb_interp.py.']]
    return parallel(lens.map(([n, l]) => () => agent(`${COMMON}

You are a SKEPTIC. Another agent audited "${it.id}" and reports the findings below. Try hard to REFUTE each one from the sources. ${l}
Verdict per finding: confirmed (you failed to refute it and saw both sides yourself), partly (true but misstated: give the corrected claim), refuted (say exactly why), unclear.

FINDINGS:
${JSON.stringify(r.findings, null, 1)}`, {label:`refute-${n}:${it.id}`, phase:'Refute', schema:VERD, effort:'high'}).then(v => ({lens:n, verdicts: v ? v.verdicts : null}), e => ({lens:n, error:String(e)}))))
      .then(v => ({id: it.id, read: r, verdicts: v}))
  })
return results
