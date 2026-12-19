import { rename } from 'node:fs/promises';
import { NodeIO } from '@gltf-transform/core';
import { ALL_EXTENSIONS } from '@gltf-transform/extensions';
import { MeshoptDecoder } from 'meshoptimizer';
await MeshoptDecoder.ready;
const io = new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({'meshopt.decoder':MeshoptDecoder});
for (const name of process.argv.slice(2)) {
    const doc = await io.read(name + '.glb');
    const root = doc.getRoot();
    for (const ext of root.listExtensionsUsed()) {
        if (ext.extensionName.includes('meshopt')) ext.dispose();
    }
    // HD가 내보낸 부호 있는 8비트 노멀을 단위 벡터로 복원한다.
    for (const mesh of root.listMeshes()) {
        for (const primitive of mesh.listPrimitives()) {
            const normal = primitive.getAttribute('NORMAL');
            if (!normal?.getNormalized()) continue;
            const values = new Float32Array(normal.getCount() * 3);
            for (let i = 0; i < normal.getCount(); i++) {
                const n = normal.getElement(i, []);
                const length = Math.hypot(...n);
                if (!(length > 0)) throw new Error('Invalid normal in ' + name);
                values.set(n.map(v => v / length), i * 3);
            }
            normal.setNormalized(false).setArray(values);
        }
    }
    const path = name + '-raw.glb';
    await io.write(path + '.tmp.glb', doc);
    await rename(path + '.tmp.glb', path);
}
