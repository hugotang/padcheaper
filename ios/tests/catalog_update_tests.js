// Public inventory coverage and consumer behavior, including incomplete facts.
const assert=require('node:assert/strict'),fs=require('node:fs');
const catalog=require('../editor/catalog.json'),facts=require('../editor/team-catalog.json');
const formation=require('../editor/formation.js').createModel(catalog);
const calc=require('../editor/team-model.js').createModel(catalog,facts,formation);
const source=require('../data/editor-supplement/latest-jp.json');
const published=source.mons.filter(r=>r.mon.num>14337).map(r=>r.mon);
assert.equal(published.length,89);assert.equal(Math.max(...published.map(c=>c.num)),14442);
assert.equal(catalog.revision,'a453f90b6565cb2a314975459d6cc7a9fe75285d');
assert.equal(catalog.cards.length,14411);assert.equal(Math.max(...catalog.cards.map(c=>c[0])),14464);
assert.deepEqual(Object.keys(facts.publicFacts),[],'the new pinned source supplies complete records for all former supplements');
for(const c of published) {
 const result=formation.search(String(c.num),false).find(r=>r.id===c.num);
 assert.ok(result,'every published new form is searchable: '+c.num);
 assert.equal(result.name,c.name);assert.deepEqual(result.awakenings,c.awokens);
 assert.equal(result.sync,c.sync_awoken);assert.equal(result.maxLevel,c.displayStats.level);
 const team=formation.selectCard(formation.empty(),0,'body',c.num);
 const link=formation.exportLink(team),roundtrip=formation.parseImport(link).team;
 assert.equal(roundtrip.slots[0].body.id,c.num);
 assert.equal(formation.exportLink(roundtrip),link,'sharing resolves defaults without changing the effective loadout');
 const r=calc.evaluate(team);
 assert.ok(r.members[0].stats.every(Number.isFinite),'former display-only cards now have numerical stat curves');
 assert.equal(r.survivalAuthorized,false,'offline facts never authorize battle mutations');
 assert.ok(r.members[0].id);assert.ok(!r.members[0].form.reason,'known transform pairs resolve without cycles');
 for(const s of r.skillOptions) assert.ok(Number.isInteger(s.id)&&s.id>0,'native skill IDs come from the new pinned table');
}
for(const id of [10548,10549,10550,10551,14338,14339,...Array.from({length:22},(_,i)=>14443+i)]) {
 assert.ok(formation.search(String(id),false).some(c=>c.id===id),'new and newly enabled forms are searchable: '+id);
}
assert.equal(formation.cards.get(14442).maxLevel,120);
assert.equal(formation.cards.get(14354).maxLevel,1);
assert.equal(formation.cards.get(14409).maxSkill,11);
assert.ok(formation.search('マグナード',false).some(c=>c.id===14359));
assert.ok(formation.search('14361',true).some(c=>c.id===14361),'Magnard weapon is included too');
assert.equal(formation.search('14359',true).length,0,'non-assist forms cannot be weapons');
assert.ok(formation.search('14424',true).some(c=>c.id===14424),'alternative high-altitude weapon is present');
const dir='ios/templates/magnard-gamewith-589197/';
const team=formation.parseImport(fs.readFileSync(dir+'formation.json','utf8')).team;
assert.deepEqual(team.slots.map(s=>s.body.id),[14359,14407,14422,14389,14383,14359]);
assert.deepEqual(team.slots.map(s=>s.assist.id),[14394,14409,13682,12968,14394,14291]);
assert.deepEqual(team.slots.map(s=>s.body.superAwakening),Array(6).fill(138));
assert.deepEqual(team.slots.map(s=>s.assist.skill),Array(6).fill(1));
assert.equal(team.badge,100);assert.deepEqual(team.slots[1].body.latents,[48]);assert.deepEqual(team.slots[3].body.latents,[41]);
assert.deepEqual(formation.parseImport(fs.readFileSync(dir+'formation-share.txt','utf8')).team,team);
const saved=formation.createLibrary(team);
assert.deepEqual(formation.selectedTeam(formation.normalizeLibrary(JSON.parse(JSON.stringify(saved)))),team);
const current=calc.evaluate(team,{phase:'current'}),final=calc.evaluate(team);
assert.deepEqual(final.members.map(m=>m.id),[14360,14408,14423,14390,14384,14360]);
assert.equal(current.skillOptions.find(s=>s.key==='0:body:0').cooldown,20);
assert.equal(final.skillOptions.find(s=>s.key==='0:body:0').cooldown,4);
assert.equal(final.skillOptions.find(s=>s.key==='1:assist:0').cooldown,15);
assert.equal(final.skillOptions.find(s=>s.key==='1:assist:0').minimumCooldown,5);
const skillModel=require('../editor/team-skills.js').createModel(facts);
assert.equal(skillModel.project(final.skillOptions,[{key:'0:body:0'}]).effects.find(e=>e.kind==='hp').value,2);
assert.throws(()=>require('../editor/team-model.js').createModel(catalog,{...facts,supplement:{...facts.supplement,sha256:'other'}},formation),/版本/);
// Preserve the incomplete-data contract with explicit synthetic missing facts,
// rather than continuing to call the now-complete release catalog incomplete.
const incomplete=JSON.parse(JSON.stringify(facts));
for(const id of [14442,14424]) {
 const published=source.mons.find(r=>r.mon.num===id).mon;
 const row=incomplete.cards.find(r=>r[0]===id);
 for(const index of [2,3,4,5,6,7,10,11])row[index]=null;
 incomplete.publicFacts[id]={stats:published.displayStats,cooldown:published.skillCooldown,
  active:published.showing_active_skills,leader:published.showing_leader_skills};
}
const incompleteCalc=require('../editor/team-model.js').createModel(catalog,incomplete,formation);
const old=require('../templates/ishida-uryu-gamewith-574233/formation.json');
for(const kind of ['body','assist']) {
 const mixed=formation.selectCard(old,2,kind,kind==='body'?14442:14424);
 const result=incompleteCalc.evaluate(mixed);
 assert.equal(result.known,false);assert.equal(result.totals.hp,null);assert.equal(result.shield.total,null);
}
for(const variant of ['recommended','duo']) {
 const dir='ios/templates/maomao-gamewith-584352/'+variant;
 const loadout=formation.parseImport(fs.readFileSync(dir+'.formation.json','utf8')).team;
 assert.deepEqual(formation.parseImport(fs.readFileSync(dir+'.formation-share.txt','utf8')).team,loadout);
 const plan=JSON.parse(fs.readFileSync(dir+'.team-plan.json','utf8'));
 assert.deepEqual(plan.formation,loadout);
 const library=formation.createLibrary(loadout);
 assert.deepEqual(formation.selectedTeam(formation.normalizeLibrary(JSON.parse(JSON.stringify(library)))),loadout);
}
console.log('Catalog update: 14,411 cards, former supplements with complete facts, new forms, Magnard/Maomao shares and explicit incomplete-data gates passed.');
