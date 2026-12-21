#pragma once

#include <string>
#include <string_view>

// The script put into each page. It finds the visible text, asks the plugin for translations and swaps
// only what is drawn: text nodes, placeholder and title, and the value of button inputs. It never
// touches what the player types, scripts, styles, code blocks or anything marked translate="no",
// class="notranslate" or data-mat="no". When the page writes a node again it is translated again,
// up to a few times per node. Texts with no translation yet are asked again, slower each time
// (they are translated while the game is paused).
namespace mcmat::webui
{
	// a_send: JS expression of a function(string) -> bool that hands a message to the plugin.
	inline std::string PageScript(std::string_view a_view, std::string_view a_send)
	{
		static constexpr std::string_view kBody = R"JS(
(function (VIEW, SEND) {
  if (window.__matOk === 1) { return; }
  window.__matOk = 1;
  var SKIP = { SCRIPT: 1, STYLE: 1, NOSCRIPT: 1, TEXTAREA: 1, INPUT: 1, CODE: 1, PRE: 1, TEMPLATE: 1, KBD: 1, SAMP: 1 };
  // Only what is drawn: aria-label and alt are not (and pages often select elements by them).
  var ATTRS = ['placeholder', 'title'];
  var LETTER = /[A-Za-z\u00C0-\u024F\u0370-\u03FF\u0400-\u04FF\u3040-\u30FF\u3400-\u9FFF\uAC00-\uD7AF]/;
  var FIGHT = 6;             // the page wrote its text back this many times within a second each: it wins for 10 s
  var dict = new Map();      // key (spaces collapsed) -> translation of the key
  var outs = new Set();      // full values written by us: never asked as source
  var asked = new Map();     // key -> { at: ms, wait: ms }
  var done = new WeakMap();  // node -> value written there
  var count = new WeakMap(); // parent element -> Map(key -> { n, at, until, node, out })
  var doneAttr = new WeakMap();
  var dirty = new Set();
  var full = true;
  var timer = 0;
  // Turns itself off if the page starts failing right after our changes: puts the original texts back
  // and tells the plugin, which leaves that page alone for the rest of the session.
  var off = false;
  var wrote = [];            // [node, attribute or null, original], to put back
  var lastWrite = 0;
  var errNear = 0, errFar = 0, nearAt = 0;
  var observer = null, ticker = 0;

  function now() { return Date.now ? Date.now() : new Date().getTime(); }
  // The key is the text with its spaces collapsed, as the file scan reads it; the spaces around it
  // are put back around the translation.
  function key(s) { return s.replace(/\s+/g, ' ').trim(); }
  function want(k) {
    return k.length > 1 && k.length <= 600 && LETTER.test(k) && k.indexOf('\u001d') < 0 && k.indexOf('\u001e') < 0 && k.indexOf('\u001f') < 0;
  }
  function dress(v, t) {
    var lead = /^\s*/.exec(v)[0];
    var trail = /\s*$/.exec(v)[0];
    return lead + t + trail;
  }
  // True when the page keeps writing the same text back right after us (a loop): leave it alone a while.
  // One record per text per parent. A write-back is our last write for that text undone within a second
  // (the node gone or its value changed); a toggle ("On"/"Off"), a re-render after seconds or a second
  // node with the same text is not a fight.
  function fighting(holder, k, attr) {
    var rs = count.get(holder);
    if (!rs || rs.size > 64) { rs = new Map(); count.set(holder, rs); }
    var r = rs.get(k);
    if (!r) { r = { n: 0, at: 0, until: 0, node: null, out: '' }; rs.set(k, r); }
    var t = now();
    if (t < r.until) { return true; }
    var undone = r.node && (attr ? r.node.getAttribute(attr) !== r.out : (r.node.isConnected === false || (r.node.nodeValue !== r.out && done.get(r.node) === r.out)));
    if (undone && t - r.at < 1000) {
      if (++r.n > FIGHT) { r.until = t + 10000; r.n = 0; r.at = t; r.node = null; return true; }
    } else if (t - r.at >= 1000) {
      r.n = 0;
    }
    r.at = t;
    return r;
  }
  var wroteFull = false;     // 5000 still on the page: stop keeping more (the filter would run on every write)
  function remember(w) {
    if (wroteFull) { return; }
    if (wrote.length >= 5000) {
      wrote = wrote.filter(function (x) { return x[0].isConnected !== false; });
      if (wrote.length >= 5000) { wroteFull = true; return; }
    }
    wrote.push(w);
  }
  function selfSkip(e) {
    if (SKIP[e.tagName] || e.isContentEditable === true) { return true; }
    if (e.getAttribute('translate') === 'no' || e.getAttribute('data-mat') === 'no') { return true; }
    return !!(e.classList && e.classList.contains('notranslate'));
  }
  function skipped(el) {
    for (var e = el; e && e.nodeType === 1; e = e.parentNode) { if (selfSkip(e)) { return true; } }
    return false;
  }
  function textNode(n, pend) {
    var v = n.nodeValue;
    if (!v || done.get(n) === v || outs.has(v)) { return; }
    var k = key(v);
    if (!want(k)) { return; }
    var p = n.parentNode;
    // An option with no value attribute submits its text: keep the original there (ours: kept current).
    if (p && p.tagName === 'OPTION' && (!p.hasAttribute('value') || p.hasAttribute('data-matv'))) {
      p.setAttribute('value', p.text); p.setAttribute('data-matv', '1');
    }
    var t = dict.get(k);
    if (t === undefined) { pend.add(k); return; }
    // Kept on the parent: a page that rewrites with textContent makes a new node each time.
    var r = fighting(p || n, k, null);
    if (r === true) { return; }
    var out = dress(v, t);
    if (outs.size > 5000) { outs.clear(); }
    remember([n, null, v]);
    lastWrite = now();
    done.set(n, out); outs.add(out); n.nodeValue = out;
    r.node = n; r.out = out;
  }
  function attrOf(el, name, pend) {
    var v = el.getAttribute(name);
    if (!v || outs.has(v)) { return; }
    var m = doneAttr.get(el);
    if (m && m[name] === v) { return; }
    var k = key(v);
    if (!want(k)) { return; }
    var t = dict.get(k);
    if (t === undefined) { pend.add(k); return; }
    if (!m) { m = {}; doneAttr.set(el, m); }
    var r = fighting(el, name + '\u0000' + k, name);
    if (r === true) { return; }
    var out = dress(v, t);
    if (outs.size > 5000) { outs.clear(); }
    remember([el, name, v]);
    lastWrite = now();
    m[name] = out; outs.add(out); el.setAttribute(name, out);
    r.node = el; r.out = out;
  }
  function button(el, pend) {
    // Fields: the hint and the tooltip are the mod's; the value is the player's, except on buttons.
    if (el.tagName !== 'INPUT' && el.tagName !== 'TEXTAREA') { return; }
    if (el.tagName === 'INPUT' && /^(button|submit|reset)$/i.test(el.type || '')) { attrOf(el, 'value', pend); }
    for (var i = 0; i < ATTRS.length; i++) { if (el.hasAttribute(ATTRS[i])) { attrOf(el, ATTRS[i], pend); } }
  }
  function element(el, pend) {
    for (var i = 0; i < ATTRS.length; i++) { if (el.hasAttribute(ATTRS[i])) { attrOf(el, ATTRS[i], pend); } }
  }
  function walk(root, pend) {
    if (!root) { return; }
    var parent = root.parentNode || null;
    if (root.nodeType === 3) {
      if (parent && parent.nodeType === 1 && !skipped(parent)) { textNode(root, pend); }
      return;
    }
    if (root.nodeType === 1) {
      if (skipped(root)) { if (!skipped(parent)) { button(root, pend); } return; }
      element(root, pend);
    } else if (root.nodeType !== 9 && root.nodeType !== 11) {
      return;
    }
    var w = document.createTreeWalker(root, 5, { acceptNode: function (n) {
      if (n.nodeType === 1 && selfSkip(n)) { button(n, pend); return 2; }
      return 1;
    } }, false);
    for (var n = w.nextNode(); n; n = w.nextNode()) {
      if (n.nodeType === 1) { element(n, pend); } else { textNode(n, pend); }
    }
  }
  function ask(pend) {
    var t = now();
    var list = [];
    pend.forEach(function (k) {
      var a = asked.get(k);
      if (a && t - a.at < a.wait) { return; }
      if (list.length < 150) {
        asked.set(k, { at: t, wait: a ? Math.min(a.wait * 2, 120000) : 4000 });
        list.push(k);
      }
    });
    if (list.length && !SEND(VIEW + '\u001e' + list.join('\u001f'))) {
      for (var i = 0; i < list.length; i++) { asked.delete(list[i]); }
    }
  }
  function pass() {
    timer = 0;
    if (off) { return; }
    var pend = new Set();
    try {
      if (full) {
        full = false;
        dirty.clear();
        walk(document.body || document.documentElement, pend);
      } else {
        var nodes = Array.from(dirty);
        dirty.clear();
        for (var i = 0; i < nodes.length; i++) { if (nodes[i].isConnected !== false) { walk(nodes[i], pend); } }
      }
    } catch (e) {}
    if (pend.size) { ask(pend); }
  }
  function later(ms) { if (!timer) { timer = setTimeout(pass, ms); } }
  window.__matApply = function (pairs) {
    if (off || !pairs || !pairs.length) { return; }
    for (var i = 0; i + 1 < pairs.length; i += 2) {
      var k = key(pairs[i]);
      var t = key(pairs[i + 1]);
      if (t && t !== k) { dict.set(k, t); asked.delete(k); }
    }
    full = true;
    later(0);
  };
  try {
    observer = new MutationObserver(function (records) {
      for (var i = 0; i < records.length; i++) {
        var r = records[i];
        if (r.type === 'childList') {
          for (var j = 0; j < r.addedNodes.length; j++) { dirty.add(r.addedNodes[j]); }
        } else {
          dirty.add(r.target);
        }
      }
      later(120);
    });
    observer.observe(document.documentElement, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ATTRS.concat(['value']) });
  } catch (e) {}
  // Texts still waiting are asked again when their wait is over (it doubles up to two minutes).
  ticker = setInterval(function () {
    var t = now();
    var due = false;
    asked.forEach(function (a) { if (t - a.at >= a.wait) { due = true; } });
    if (due) { full = true; later(0); }
  }, 5000);
  function stop() {
    off = true;
    try { if (observer) { observer.disconnect(); } } catch (e) {}
    clearInterval(ticker);
    for (var i = wrote.length - 1; i >= 0; i--) {
      var w = wrote[i];
      try {
        if (w[1] === null) {
          if (done.get(w[0]) === w[0].nodeValue) { w[0].nodeValue = w[2]; }
        } else {
          var m = doneAttr.get(w[0]);
          if (m && m[w[1]] === w[0].getAttribute(w[1])) { w[0].setAttribute(w[1], w[2]); }
        }
      } catch (e) {}
    }
    wrote = [];
    try { SEND(VIEW + '\u001e\u001doff'); } catch (e) {}
  }
  function failed(e) {
    if (off) { return; }
    if (e && e.type === 'error' && e.target !== window) { return; }  // a missing image or file, not the page's code
    var t = now();
    if (lastWrite && t - lastWrite < 2000) {
      if (t - nearAt > 10000) { errNear = 0; nearAt = t; }  // only a burst counts, not errors hours apart
      ++errNear;
    } else {
      ++errFar;
    }
    // Three failures within 10 s, right after our writes, none at other times: the page does not like the changes.
    if (errNear >= 3 && errFar === 0) { stop(); }
  }
  try {
    window.addEventListener('error', failed, true);
    window.addEventListener('unhandledrejection', failed, true);
  } catch (e) {}
  later(0);
})
)JS";
		std::string out;
		out.reserve(kBody.size() + a_view.size() + a_send.size() + 16);
		out += kBody;
		out += "(\"";
		out += a_view;
		out += "\", ";
		out += a_send;
		out += ");";
		return out;
	}
}
