// Tripo의 Meshopt 압축을 풀고 노멀을 단위 벡터로 복원한다. 이미지와 UV는 유지한다.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdir, readFile, rename, writeFile } from 'node:fs/promises';
import { join, resolve } from 'node:path';
import { NodeIO } from '@gltf-transform/core';
import { ALL_EXTENSIONS } from '@gltf-transform/extensions';
import { MeshoptDecoder } from 'meshoptimizer';

const [source, output, ...names] = process.argv.slice(2);
assert(source && output, 'Expected model directory and output directory');
assert.notEqual(resolve(source, 'source'), resolve(output, 'standard'));
const models = JSON.parse(await readFile(join(source, 'models.json'), 'utf8')).models;
const assets = new Map(models.map(model => [model.key, model]));
const selected = names.length ? names : [...assets.keys()];
await MeshoptDecoder.ready;
const io = new NodeIO().registerExtensions(ALL_EXTENSIONS)
    .registerDependencies({ 'meshopt.decoder': MeshoptDecoder });

await mkdir(join(output, 'standard'), { recursive: true });
for (const key of selected) {
    const model = assets.get(key);
    assert(model, 'Unknown model ' + key);
    const bytes = await readFile(join(source, 'source', key + '.glb'));
    assert.equal(createHash('sha256').update(bytes).digest('hex'), model.sha256, key);
    const doc = await io.readBinary(bytes);
    const root = doc.getRoot();
    const primitives = root.listMeshes().flatMap(mesh => mesh.listPrimitives());
    assert.equal(primitives.length, 1);
    const p = primitives[0];
    assert.deepEqual(p.listSemantics().sort(), ['NORMAL', 'POSITION', 'TEXCOORD_0']);
    assert.equal(p.getMode(), 4);
    const mat = p.getMaterial();
    assert(mat.getNormalTexture() && mat.getMetallicRoughnessTexture() && mat.getBaseColorTexture());
    for (const ext of root.listExtensionsUsed()) {
        if (ext.extensionName.includes('meshopt') || ext.extensionName === 'KHR_mesh_quantization') ext.dispose();
    }
    for (const attr of p.listAttributes()) {
        const values = new Float32Array(attr.getCount() * attr.getElementSize());
        for (let i = 0; i < attr.getCount(); i++) {
            const a = attr.getElement(i, []);
            const scale = attr === p.getAttribute('NORMAL') ? Math.hypot(...a) : 1;
            assert(a.every(Number.isFinite) && scale > 0);
            values.set(a.map(x => x / scale), i * a.length);
        }
        attr.setNormalized(false).setArray(values);
    }
    const path = join(output, 'standard', key + '.glb');
    await writeFile(path + '.part', await io.writeBinary(doc));
    await rename(path + '.part', path);
}
