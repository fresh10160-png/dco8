/* the window at the top follows the install: the drawing moves with the bytes, and the word beside it says where it is */
(() => {
  const $ = i => document.getElementById(i), bar = $("bar"), st = $("status"), al = $("alert"), V = $("count").textContent; let was = "";
  const show = () => {
    const v = Math.floor(bar.value), bad = !!al.textContent && v > 0, done = !bad && v >= 100, k = bad ? "STOPPED" : done ? "DONE" : v > 0 ? "WRITING" : "VERSION", n = k + v;
    if (n === was) return; was = n; paint(v / 100); $("word").textContent = k; $("count").textContent = bad ? "" : v > 0 ? v + "%" : V; $("manualkey").classList.toggle("on", done);
  };
  show(); setInterval(show, 200);
})();
