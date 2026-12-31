import { useEffect, useRef, useState } from 'react';
import type { LayersModel } from '@tensorflow/tfjs';
import { LABELS, SIDE, rgbaToInput, trainVision, visionPredict, scoreVision, exportVisionWeights, type VisionExample } from './visionModel';

export default function VisionLab() {
  const video = useRef<HTMLVideoElement>(null);
  const camera = useRef<MediaStream | null>(null);
  const model = useRef<LayersModel | null>(null);
  const [ready, setReady] = useState(false);
  const [examples, setExamples] = useState<VisionExample[]>([]);
  const [label, setLabel] = useState(0);
  const [phase, setPhase] = useState<'train' | 'test'>('train');
  const [trained, setTrained] = useState(false);
  const [busy, setBusy] = useState(false);
  const [epoch, setEpoch] = useState(0);
  const [error, setError] = useState('');
  const [scores, setScores] = useState<number[] | null>(null);
  const [report, setReport] = useState<ReturnType<typeof scoreVision>>(null);

  useEffect(() => () => { camera.current?.getTracks().forEach(t => t.stop()); model.current?.dispose(); }, []);

  const startCamera = async () => {
    setError('');
    try {
      if (!video.current) return;
      camera.current?.getTracks().forEach(t => t.stop());
      camera.current = await navigator.mediaDevices.getUserMedia({ video: true, audio: false });
      video.current.srcObject = camera.current;
      await video.current.play();
      setReady(true);
    } catch (e) { setError(String(e)); }
  };

  function captureInput(): number[] {
    const source = video.current;
    if (!source || !source.videoWidth) throw new Error('Start the camera first.');
    const canvas = document.createElement('canvas');
    canvas.width = canvas.height = SIDE;
    const ctx = canvas.getContext('2d')!;
    const size = Math.min(source.videoWidth, source.videoHeight);
    ctx.drawImage(source, (source.videoWidth - size) / 2, (source.videoHeight - size) / 2, size, size, 0, 0, SIDE, SIDE);
    return rgbaToInput(ctx.getImageData(0, 0, SIDE, SIDE).data);
  }

  const capture = () => {
    try {
      const pixels = captureInput();
      if (phase === 'train') { model.current?.dispose(); model.current = null; setTrained(false); }
      setExamples(old => [...old, { label, split: phase, pixels }]);
      setReport(null); setScores(null); setError('');
    } catch (e) { setError(String(e)); }
  };

  const train = async () => {
    setBusy(true); setEpoch(0); setError(''); setReport(null); setScores(null);
    try {
      const next = await trainVision(examples, setEpoch);
      model.current?.dispose(); model.current = next; setTrained(true);
      setPhase('test');
    } catch (e) { setError(String(e)); }
    finally { setBusy(false); }
  };

  async function exportWeights() {
    if (!model.current) return;
    const data = await exportVisionWeights(model.current);
    const url = URL.createObjectURL(new Blob([JSON.stringify(data)], { type: 'application/json' }));
    const link = document.createElement('a'); link.href = url; link.download = 'ndani-vision-lab-weights.json'; link.click(); URL.revokeObjectURL(url);
  }

  return <main className="max-w-3xl mx-auto p-5 space-y-5">
    <h1 className="heading-lg">Ndani Nano — Vision Lab</h1>
    <p>Teacher experiment: teach the computer to tell two objects apart and recognize the empty background. Browser-only; XIAO camera and on-board inference are not connected yet.</p>
    <div className="bg-amber-50 border border-amber-200 rounded-xl p-4">Point the camera only at objects on a desk, not people, names or schoolwork. Photos are reduced to 24×24 numbers in memory; refreshing clears them. Nothing is uploaded by this lab.</div>
    <section className="card space-y-3">
      <video ref={video} muted playsInline className="w-full max-w-md aspect-square object-cover bg-slate-900 rounded-xl" />
      <button className="btn-primary" disabled={busy || ready} onClick={startCamera}>Start camera</button>
      {ready && <button className="btn-secondary ml-2" disabled={busy} onClick={() => { camera.current?.getTracks().forEach(t => t.stop()); setReady(false); }}>Stop camera</button>}
      <div className="flex flex-wrap gap-2">
        {LABELS.map((name, index) => <button key={name} disabled={busy} onClick={() => setLabel(index)} className={label === index ? 'btn-primary' : 'btn-secondary'}>{name}</button>)}
      </div>
      <p>{phase === 'train' ? 'Training: move the object between every photo.' : 'Testing: use new angles, light or backgrounds. These photos never enter training.'}</p>
      <button className="btn-primary" disabled={!ready || busy} onClick={capture}>Capture {phase} photo</button>
      <div className="grid grid-cols-3 gap-2">
        {LABELS.map((name, index) => <div className="bg-slate-100 rounded p-3" key={name}><strong>{name}</strong><p>{examples.filter(e => e.label === index && e.split === 'train').length} training</p><p>{examples.filter(e => e.label === index && e.split === 'test').length} testing</p></div>)}
      </div>
      <button className="btn-primary" onClick={train} disabled={busy || LABELS.some((_, i) => examples.filter(e => e.label === i && e.split === 'train').length < 5)}>{busy ? `Training ${epoch}/20` : 'Train locally'}</button>
      <button className="btn-secondary ml-2" disabled={busy} onClick={() => { setPhase('train'); setReport(null); }}>Collect more training photos</button>
      <button className="btn-secondary ml-2" disabled={busy || !trained} onClick={() => { setPhase('test'); setExamples(old => old.filter(e => e.split === 'train')); setReport(null); }}>Start fresh test set</button>
    </section>
    <section className="card space-y-3">
      <h2 className="heading-md">Test with new examples</h2>
      <button className="btn-primary" disabled={!trained || !ready || busy} onClick={() => { try { if (model.current) setScores(visionPredict(model.current, captureInput())); } catch(e) { setError(String(e)); } }}>Predict current object</button>
      {scores && <ul>{LABELS.map((name, i) => <li key={name}>{name}: {Math.round(scores[i] * 100)}% confidence</li>)}</ul>}
      <button className="btn-secondary" disabled={!trained || busy || LABELS.some((_, i) => examples.filter(e => e.label === i && e.split === 'test').length < 3)} onClick={() => { if (model.current) setReport(scoreVision(examples, p => visionPredict(model.current!, p))); }}>Score reserved photos (3+ per class)</button>
      {report && <div><p className="font-bold">{report.correct}/{report.total} correct — browser only</p>{LABELS.map((name, i) => <p key={name}>{name}: {report.matrix[i][i]}/{report.matrix[i].reduce((a,b) => a+b,0)} correct</p>)}<p>Small formative test; collect fresh examples after tuning.</p></div>}
      <button className="btn-secondary" disabled={!trained || busy} onClick={() => void exportWeights().catch(e => setError(String(e)))}>Export diagnostic weights (not deployable yet)</button>
    </section>
    {error && <p role="alert" className="text-rose-800 bg-rose-50 p-3 rounded">{error}</p>}
  </main>;
}
