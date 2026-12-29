import {readFile, writeFile} from 'node:fs/promises';
const base = 'https://spe-i-cyd-gitcheck.pages.dev';
const url = new URL(process.env.SITE_URL || base);
if (url.protocol !== 'https:' || url.href !== url.origin + '/') {
  throw new Error('SITE_URL must be an HTTPS origin without a path');
}
for (const name of ['index.html','robots.txt','sitemap.xml','llms.txt']) {
  const file = 'site/' + name;
  const text = await readFile(file, 'utf8');
  await writeFile(file, text.replaceAll(base, url.origin));
}
