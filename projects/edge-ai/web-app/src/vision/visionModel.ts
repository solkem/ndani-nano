import * as tf from '@tensorflow/tfjs';

export const SIDE = 24;
export const PIXELS = SIDE * SIDE;
export const LABELS = ['Object A', 'Object B', 'Background'] as const;
export type VisionExample = { label: number; split: 'train' | 'test'; pixels: number[] };

// Contract v1: 24×24 RGBA canvas, row-major, integer RGB luma,
// normalized by 255. No rotation, contrast stretching or augmentation.
export function rgbaToInput(rgba: ArrayLike<number>): number[] {
  if (rgba.length !== PIXELS * 4) throw new Error('Expected a 24×24 RGBA image');
  return Array.from({ length: PIXELS }, (_, i) => {
    const j = i * 4;
    return ((77 * rgba[j] + 150 * rgba[j + 1] + 29 * rgba[j + 2] + 128) >> 8) / 255;
  });
}

export function createVisionModel(): tf.Sequential {
  const model = tf.sequential();
  model.add(tf.layers.dense({ inputShape: [PIXELS], units: 32, activation: 'relu' }));
  model.add(tf.layers.dense({ units: LABELS.length, activation: 'softmax' }));
  model.compile({ optimizer: tf.train.adam(0.001), loss: 'categoricalCrossentropy', metrics: ['accuracy'] });
  return model;
}

export async function trainVision(examples: VisionExample[], onEpoch: (epoch: number) => void) {
  const training = examples.filter(e => e.split === 'train');
  if (LABELS.some((_, i) => training.filter(e => e.label === i).length < 5)) {
    throw new Error('Capture 5 or more training photos for each class.');
  }
  if (training.some(e => !Number.isInteger(e.label) || e.label < 0 || e.label >= LABELS.length ||
      e.pixels.length !== PIXELS || e.pixels.some(p => !Number.isFinite(p) || p < 0 || p > 1))) {
    throw new Error('Invalid training image');
  }
  const model = createVisionModel();
  const xs = tf.tensor2d(training.map(e => e.pixels), [training.length, PIXELS]);
  const ys = tf.tidy(() => tf.oneHot(tf.tensor1d(training.map(e => e.label), 'int32'), LABELS.length));
  try {
    await model.fit(xs, ys, { epochs: 20, batchSize: 8, shuffle: true,
      callbacks: { onEpochEnd: (epoch) => onEpoch(epoch + 1) } });
    return model;
  } catch (error) {
    model.dispose();
    throw error;
  } finally {
    xs.dispose();
    ys.dispose();
  }
}

export function visionPredict(model: tf.LayersModel, pixels: number[]) {
  return tf.tidy(() => Array.from((model.predict(tf.tensor2d([pixels], [1, PIXELS])) as tf.Tensor).dataSync()));
}

export function scoreVision(examples: VisionExample[], predict: (pixels: number[]) => number[]): { correct: number; total: number; matrix: number[][] } | null {
  const testing = examples.filter(e => e.split === 'test');
  if (LABELS.some((_, i) => testing.filter(e => e.label === i).length < 3)) return null;
  const matrix = LABELS.map(() => LABELS.map(() => 0));
  let correct = 0;
  for (const example of testing) {
    const scores = predict(example.pixels);
    const predicted = scores.indexOf(Math.max(...scores));
    matrix[example.label][predicted]++;
    if (predicted === example.label) correct++;
  }
  return { correct, total: testing.length, matrix };
}

/** Diagnostic model export, not a firmware-compatible deployment format. */
export async function exportVisionWeights(model: tf.LayersModel) {
  const weights = await Promise.all(model.getWeights().map(async w => ({
    shape: w.shape, values: Array.from(await w.data()),
  })));
  return { format: 'ndani-vision-lab-v1', input: [SIDE, SIDE], labels: LABELS,
    preprocessing: 'rgba-luma-77-150-29-round-shift8-div255-row-major',
    architecture: [PIXELS, 32, LABELS.length], layout: 'tfjs-dense-input-major', weights };
}
