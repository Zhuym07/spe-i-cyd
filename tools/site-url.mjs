import {readFile, writeFile} from 'node:fs/promises';
const base = 'https://spf-i.ckar.fly';
const url = new URL(process.env.SITE_URL || base);
if (url.protocol !== 'https:' || url.href !== url.origin + '/') {
  throw new Error('SITE_URL must be an HTTPS origin without a path');
}
for (const name of ['index.html','robots.txt','sitemap.xml','llms.txt']) {
  const file = 'site/' + name;
  let text = await readFile(file, 'utf8');
  const commit = process.env.CF_PAGES_COMMIT_SHA;
  if (name === 'index.html' && /^[a-f0-9]{40}$/i.test(commit || '')) {
    text = text.replace('src="/app.js"', 'src="/app.js?build='+commit+'"');
  }
  await writeFile(file, text.replaceAll(base, url.origin));
}
