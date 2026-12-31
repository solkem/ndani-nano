import { describe, it, expect } from 'vitest';
import { rgbaToInput, PIXELS, LABELS, scoreVision, trainVision, visionPredict, exportVisionWeights, type VisionExample } from './visionModel';

describe('vision lab', () => {
  it('uses row-major integer luma and ignores alpha', () => {
    const rgba = new Uint8ClampedArray(PIXELS * 4);
    rgba.set([255, 0, 0, 255, 0, 255, 0, 0, 0, 0, 255, 255, 255, 255, 255, 1]);
    expect(rgbaToInput(rgba).slice(0, 4)).toEqual([77 / 255, 149 / 255, 29 / 255, 1]);
    expect(() => rgbaToInput([0])).toThrow();
  });
  it('scores only reserved examples and requires every class', () => {
    const examples: VisionExample[] = LABELS.flatMap((_, label) =>
      Array.from({ length: 3 }, () => ({ label, split: 'test', pixels: [label] })));
    const result = scoreVision([...examples, { label: 0, split: 'train', pixels: [2] }], p => LABELS.map((_, i) => i === p[0] ? 1 : 0));
    expect(result).toMatchObject({ correct: 9, total: 9 });
    expect(scoreVision(examples.slice(0, 8), () => [1, 0, 0])).toBeNull();
  });
  it('trains and exports a small three-class network without using reserved examples', async () => {
    const examples: VisionExample[] = LABELS.flatMap((_, label) =>
      Array.from({ length: 5 }, () => ({ label, split: 'train', pixels: Array(PIXELS).fill(label / 2) })));
    // Invalid test photo must never enter training tensor preparation.
    const model = await trainVision([...examples, { label: 0, split: 'test', pixels: [] }], () => {});
    try {
      expect(visionPredict(model, examples[0].pixels)).toHaveLength(3);
      const exported = await exportVisionWeights(model);
      expect(exported.weights.map(w => w.shape)).toEqual([[576, 32], [32], [32, 3], [3]]);
    } finally { model.dispose(); }
  }, 30000);
});
