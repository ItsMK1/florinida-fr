// Build the public /fr feed from published text. Never run code from a release tag.
const assert = require('node:assert/strict');
const {execFileSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const repo = 'ItsMK1/florinida-fr';
const validTag = /^v\d+(?:\.\d+){2,3}$/;
const clean = s => s.replace(/!?\[([^\]]*)\]\([^)]+\)/g, '$1')
  .replace(/\*\*|~~|`/g, '').replace(/^\s*(?:[-*+]|\d+\.)\s+/, '').trim();
const lines = s => s.replaceAll('\r','').replace(/<!--[\s\S]*?-->/g,'')
  .replace(/^(?:~~~|```)[^\n]*\n[\s\S]*?^(?:~~~|```).*$/gm,'').split('\n');
function sections(text) {
  const items = [{title:'', rows:[]}];
  for (const row of lines(text)) {
    const heading = row.match(/^##\s+(.+)/);
    if (heading) items.push({title:clean(heading[1]),rows:[]});
    else items.at(-1).rows.push(row.trim());
  }
  return items;
}
function list(rows=[]) {
  return rows.filter(r=>r && !/^(?:#|\||!\[|\[.*\]\(https?:|[*]*Known issues|[*]*Verification)/i.test(r))
    .map(clean).filter(Boolean);
}
function build(latest, releases, readme, notes) {
  const tag = latest.tag_name;
  assert(validTag.test(tag) && !latest.draft && !latest.prerelease && Date.parse(latest.published_at));
  const body = latest.body || '';
  const guide = sections(readme);
  const announcements = [...sections(body), ...sections(notes)];
  const pick = (re, source=[...announcements,...guide]) => list(source.find(s=>re.test(s.title))?.rows);
  const install = guide.find(s=>/^install/i.test(s.title))?.rows || [];
  const support = pick(/^(supported builds?|compatibility|requirements)\b/i);
  if (!support.length) {
    const intro = [...sections(body)[0].rows, ...install].map(clean)
      .find(s=>/\b(?:build|scarlett)\s+\d+\.\d+/i.test(s));
    if (intro) support.push(intro.split(/(?<=\.)\s+/)[0]);
  }
  const launchers = install.filter(r=>r.startsWith('|')).slice(2).map(r=>
    r.split('|').slice(1,-1).map(clean)).filter(row=>row.length===4)
    .map(([name,folder,hook,note])=>({name,folder,hook,note}));
  const features = pick(/^(?:key |new )?features\b/i);
  if (!features.length) {
    for (const {title,rows} of guide) {
      if (!title || /^(install|your first shift|controls|troubleshooting|credits|known|support|compatibility|requirements|roadmap|future|plans|what.s next|changelog|license|download|testing|faq)/i.test(title)) continue;
      const calls = rows.filter(r=>r.startsWith('|')).slice(2).map(r=>clean(r.split('|')[1]));
      const paragraphs = list(rows);
      const intro = (title==='Custody and booking' && paragraphs[1] ? paragraphs.slice(1) : paragraphs).slice(0, title==='Mobile data terminal' ? 3 : 1)
        .map(s=>title==='Custody and booking' ? s.split(/(?<=\.)\s+/).slice(-1)[0] : s.split(/(?<=\.)\s+/)[0]).join(' ');
      if (intro) features.push(title+' — '+(calls.length ? calls.join(', ')+'. ' : '')+intro);
    }
  }
  const plans = pick(/^(future plans|roadmap|what.s next|planned features|next steps|upcoming)\b/i);
  const labeled = label => lines(body).map(clean).find(r=>label.test(r))?.replace(label,'') || '';
  const verification = labeled(/^Verification[.:]\s*/i);
  const issues = labeled(/^Known issues[.:]\s*/i);
  const changes = pick(/^(changelog|changes|highlights|what.s new|release notes)\b/i);
  if (!changes.length) changes.push(...list(lines(body)).slice(0,8));
  const history = releases.filter(r=>validTag.test(r.tag_name) && r.tag_name!==tag &&
    !r.draft && !r.prerelease && Date.parse(r.published_at)<Date.parse(latest.published_at))
    .slice(0,5).map(r=>({tag:r.tag_name,name:clean(r.name||r.tag_name)}));
  for (const [name,items] of Object.entries({features,support,changes})) {
    assert(items.length, 'Missing '+name+' in release or tagged documentation');
  }
  const result = {schema:1,tag,published:latest.published_at,features,support,launchers,changes,
    plans,verification,issues,history};
  assert(Buffer.byteLength(JSON.stringify(result))<65536,'Release details exceed 64 KiB');
  return result;
}
if (require.main===module) {
  const run = (cmd,...args)=>execFileSync(cmd,args,{encoding:'utf8',windowsHide:true,maxBuffer:8*1024*1024}).trim();
  const api = suffix=>JSON.parse(run('gh','api','repos/'+repo+'/releases'+suffix));
  const latest = api('/latest');
  assert(validTag.test(latest.tag_name) && !latest.draft && !latest.prerelease);
  const commit = run('git','rev-parse','--verify','refs/tags/'+latest.tag_name+'^{commit}');
  run('git','merge-base','--is-ancestor',commit,'HEAD');
  const read = file=>run('git','cat-file','blob',commit+':'+file);
  const notes = run('git','ls-tree','--name-only',commit,'RELEASE-NOTES.md') ? read('RELEASE-NOTES.md') : '';
  const feed = build(latest,api('?per_page=20'),read('README.md'),notes);
  const out = process.argv[2] || '_site';
  fs.mkdirSync(out,{recursive:true});
  fs.writeFileSync(path.join(out,'latest.json'),JSON.stringify(feed,null,2)+'\n');
  console.log(feed.tag,commit,feed.features.length,'features,',feed.changes.length,'changes');
}
module.exports = build;
