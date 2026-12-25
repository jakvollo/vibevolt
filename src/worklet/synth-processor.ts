import { VoltDspHost, type WorkletMessage } from '../dsp/host.ts';

declare class AudioWorkletProcessor {
  readonly port: MessagePort;
  constructor();
}
declare function registerProcessor(name: string, processorCtor: new () => AudioWorkletProcessor): void;
declare const sampleRate: number;

class VibeVoltProcessor extends AudioWorkletProcessor {
  private host = new VoltDspHost();
  private notifyCounter = 0;

  constructor() {
    super();
    this.port.onmessage = (ev: MessageEvent<WorkletMessage>) => {
      this.host.handleMessage(ev.data);
    };
  }

  process(_inputs: Float32Array[][], outputs: Float32Array[][]): boolean {
    const out = outputs[0];
    if (!out || out.length === 0) return true;
    const n = out[0].length;
    const fs = typeof sampleRate === 'number' ? sampleRate : 48000;

    this.host.renderMultiBus(outputs, n, fs);

    this.notifyCounter++;
    if (this.notifyCounter >= 15) {
      this.notifyCounter = 0;
      this.port.postMessage({
        type: 'steps',
        steps: this.host.getSteps(),
      });
      this.port.postMessage({
        type: 'meters',
        meters: this.host.getMeters(),
      });
    }

    return true;
  }
}

registerProcessor('vibevolt-processor', VibeVoltProcessor);
