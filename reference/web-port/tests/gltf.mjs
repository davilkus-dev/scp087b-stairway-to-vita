import validator from 'gltf-validator';
import fs from 'node:fs/promises';
import path from 'node:path';
const root=path.resolve(import.meta.dirname,'..');
const manifest=JSON.parse(await fs.readFile(path.join(root,'public/assets/manifest.json')));
const results=[];
for (const [id,model] of Object.entries(manifest.models)) {
 const file=path.join(root,'public',model.url);
 const report=await validator.validateBytes(new Uint8Array(await fs.readFile(file)),{uri:model.url,externalResourceFunction:async uri=>new Uint8Array(await fs.readFile(path.resolve(path.dirname(file),decodeURIComponent(uri))))});
 results.push({id,errors:report.issues.numErrors,warnings:report.issues.numWarnings,messages:report.issues.messages});
}
await fs.writeFile(path.join(root,'reports/gltf-validation.json'),JSON.stringify(results,null,2));
if(results.some(r=>r.errors)) throw new Error('GLB validation failed');
console.log(`${results.length} GLBs validated; zero errors.`);
