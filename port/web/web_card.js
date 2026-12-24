// Firefox looks whether the graphics card has finished something when it is handed more work, and else only ten times a second (seen in
// Firefox 162; its bugs 1870699 and 2008103). A picture that took the card longer than a refresh was then followed by a gap of up to
// 100 ms: the program waits with two pictures under way, and the browser itself holds back the next refresh. So while an answer is
// owed, hand over nothing every few ms: it looks then. By a timer, as the refresh is what does not come. Other browsers answer at once.
(() => {
  if (typeof navigator === 'undefined' || !/ Gecko\/\d/.test(navigator.userAgent) || !globalThis.GPUQueue) return;
  const queue = GPUQueue.prototype, done = queue.onSubmittedWorkDone, submit = queue.submit;
  const timer = globalThis.setTimeout; // not the one that web_perf.js counts
  let owed = 0, asking = false, wait = 2;
  queue.onSubmittedWorkDone = function () {
    const ask = () => {
      asking = owed > 0;
      if (asking) {
        submit.call(this, []);
        timer(ask, wait);
        wait = Math.min(20, wait * 1.5); // a card that is behind is not helped by more to do
      }
    };
    const answer = done.call(this), settled = () => { owed--; wait = 2; };
    owed++;
    answer.then(settled, settled);
    if (!asking) {
      asking = true;
      timer(ask, 2);
    }
    return answer;
  };
})();
