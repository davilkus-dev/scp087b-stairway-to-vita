export class FrameClock {
  last = -Infinity;
  limit = 60;
  due(now) {
    if(this.limit===0){this.last=now;return true;}
    const step = 1000 / this.limit;
    if (now - this.last < step - 0.01) return false;
    this.last = Number.isFinite(this.last) && now - this.last < 250
      ? this.last + Math.floor((now - this.last + 0.01) / step) * step : now;
    return true;
  }
  reset() { this.last = -Infinity; }
}
