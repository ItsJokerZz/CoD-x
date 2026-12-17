(function () {
  'use strict';

  var output = document.getElementById('output');
  var logs = document.getElementById('logs');
  var logOut = document.getElementById('logout');
  var filter = document.getElementById('filter');
  var clear = document.getElementById('clear');
  var tabConsole = document.getElementById('tab-console');
  var tabLogs = document.getElementById('tab-logs');
  var unread = document.getElementById('unread');
  var suggest = document.getElementById('suggest');
  var form = document.getElementById('entry');
  var input = document.getElementById('line');
  var state = document.getElementById('state');
  var win = document.getElementById('window');

  var COLORS = { '0': '#000000', '1': '#ff5c5c', '2': '#00ff00', '3': '#ffff00', '4': '#0000ff', '5': '#00ffff', '6': '#ff5cff', '7': '#ffffff', '8': null, '9': '#a0a0a0' };
  var COLOR_PATTERN = /\^([0-9])/g;
  var VALUE_WORDS = { set: 1, seta: 1, setu: 1, sets: 1, setd: 1, toggle: 1, togglep: 1, reset: 1 };
  var ROW_LIMIT = 2000;
  var MATCH_LIMIT = 24;
  var NAME_LIMIT = 24;
  var ENUM_LIMIT = 16;
  var VALUE_BATCH = 24;
  var HISTORY_LIMIT = 32;
  var LINE_PX = 16;
  var PAGE_LINES = 2;
  var WHEEL_LINES = 2;
  var WHEEL_FAST = 6;
  var VALUE_LIFETIME = 2500;
  var POLL_MS = 350;
  var REPLY_WINDOW = 2500;

  var since = 0;
  var clears = -1;
  var names = [];
  var history = [];
  var historyAt = -1;
  var draft = '';
  var matches = [];
  var picked = -1;
  var cycleStem = null;
  var prefixOnly = true;
  var details = {};
  var detailWanted = {};
  var context = null;
  var values = {};
  var valueTimer = 0;
  var DETAIL_RETRY_MS = 500;
  var failures = 0;
  var lastCommandAt = 0;
  var unseen = 0;
  var onLogs = false;

  function setState(online) {
    state.textContent = online ? 'online - ' + names.length + ' names' : 'offline';
    state.className = online ? 'online' : 'offline';
  }

  function paint(row, source) {
    var color = null;
    var last = 0;
    var pattern = new RegExp(COLOR_PATTERN.source, 'g');
    var found;

    function put(chunk) {
      if (!chunk) {
        return;
      }
      var node = document.createElement('span');
      if (color === 'rainbow') {
        node.className = 'rainbow';
      } else if (color) {
        node.style.color = color;
      }
      node.textContent = chunk;
      row.appendChild(node);
    }

    while ((found = pattern.exec(source)) !== null) {
      put(source.slice(last, found.index));
      color = COLORS[found[1]] || null;
      last = found.index + 2;
    }
    put(source.slice(last));
  }

  function makeRow(source, kind, asCommand) {
    var row = document.createElement('div');
    var shown = source;

    row.className = 'row';

    if (kind === 1) {
      row.className += ' k1';
    } else if (kind === 2) {
      row.className += ' k2';
    } else if (kind === 3) {
      row.className += ' k3';
    } else if (asCommand) {
      row.className += ' cmd';
      shown = ']' + shown.slice(10);
    }

    paint(row, shown);

    return row;
  }

  function nearBottom(pane) {
    return pane.scrollHeight - pane.scrollTop - pane.clientHeight < 40;
  }

  function addRows(pane, rows) {
    var stick = nearBottom(pane);
    var fragment = document.createDocumentFragment();

    rows.forEach(function (row) {
      fragment.appendChild(row);
    });

    pane.appendChild(fragment);

    while (pane.childNodes.length > ROW_LIMIT) {
      pane.removeChild(pane.firstChild);
    }

    if (stick) {
      pane.scrollTop = pane.scrollHeight;
    }
  }

  function hideByFilter(row) {
    var needle = filter.value.toLowerCase();

    row.hidden = needle !== '' && row.textContent.toLowerCase().indexOf(needle) < 0;
  }

  function applyFilter() {
    Array.prototype.forEach.call(logOut.childNodes, hideByFilter);
  }

  function showUnread() {
    unread.textContent = unseen > 99 ? '99+' : String(unseen);
    unread.hidden = unseen === 0;
  }

  function switchTab(toLogs) {
    onLogs = toLogs;
    tabConsole.className = toLogs ? '' : 'on';
    tabLogs.className = toLogs ? 'on' : '';
    win.hidden = toLogs;
    logs.hidden = !toLogs;
    form.hidden = toLogs;
    matches = [];
    render();

    if (toLogs) {
      unseen = 0;
      showUnread();
      logOut.scrollTop = logOut.scrollHeight;
      filter.focus();
    } else {
      output.scrollTop = output.scrollHeight;
      input.focus();
    }
  }

  function poll() {
    fetch('/api/log?since=' + since, { cache: 'no-store' })
      .then(function (response) {
        if (!response.ok) {
          throw new Error(String(response.status));
        }
        return response.text();
      })
      .then(function (body) {
        var consoleRows = [];
        var logRows = [];

        failures = 0;
        setState(true);

        body.split('\n').forEach(function (line) {
          if (!line) {
            return;
          }

          if (line.charAt(0) === '#') {
            var head = line.slice(1).split(' ');
            var cleared = parseInt(head[1], 10);
            if (parseInt(head[0], 10) < since) {
              since = 0;
              output.textContent = '';
              logOut.textContent = '';
            }
            if (!isNaN(cleared) && clears >= 0 && cleared !== clears) {
              output.textContent = '';
              logOut.textContent = '';
              consoleRows = [];
              logRows = [];
              history = [];
              historyAt = -1;
              unseen = 0;
              showUnread();
            }
            if (!isNaN(cleared)) {
              clears = cleared;
            }
            return;
          }

          var parts = line.split('\t');
          var seq = parseInt(parts[0], 10);

          if (isNaN(seq)) {
            return;
          }

          var kind = parseInt(parts[1], 10);
          var source = parts.slice(2).join('\t');
          var body = source.replace(/^\[\d+\.\d+\] /, '');
          var command = kind === 0 && body.indexOf('[console] ') === 0;
          var row = makeRow(source, kind, false);

          since = Math.max(since, seq);

          if (kind !== 3) {
            hideByFilter(row);
            logRows.push(row);
          }

          if (command) {
            lastCommandAt = Date.now();
            consoleRows.push(makeRow(body, kind, true));
          } else if (kind === 2 || kind === 3 || (kind === 1 && Date.now() - lastCommandAt < REPLY_WINDOW)) {
            consoleRows.push(makeRow(source, kind, false));
          }
        });

        if (consoleRows.length) {
          addRows(output, consoleRows);
        }

        if (logRows.length) {
          addRows(logOut, logRows);

          if (!onLogs) {
            unseen += logRows.length;
            showUnread();
          }
        }

        setTimeout(poll, POLL_MS);
      })
      .catch(function () {
        failures += 1;

        if (failures > 2) {
          setState(false);
        }

        setTimeout(poll, 1500);
      });
  }

  function loadNames() {
    fetch('/api/names', { cache: 'no-store' })
      .then(function (response) {
        return response.ok ? response.text() : '';
      })
      .then(function (body) {
        var list = [];

        body.split('\n').forEach(function (line) {
          var name = line.slice(2);

          if (name) {
            list.push({ name: name, lower: name.toLowerCase(), kind: line.charAt(0) === 'c' ? 'cmd' : 'dvar', order: list.length });
          }
        });

        list.sort(function (a, b) {
          if (a.kind !== b.kind) {
            return a.kind === 'dvar' ? -1 : 1;
          }

          if (a.kind === 'cmd') {
            return a.order - b.order;
          }

          return a.lower < b.lower ? -1 : a.lower > b.lower ? 1 : 0;
        });

        names = list;
        setState(failures <= 2);
      })
      .catch(function () {});
  }

  function readContext() {
    var value = input.value;
    var lead = value.match(/^\s*[\\\/]?\s*/)[0].length;
    var body = value.slice(lead);
    var space = body.search(/\s/);
    var first = space < 0 ? body : body.slice(0, space);
    var lowerFirst = first.toLowerCase();

    if (space >= 0 && VALUE_WORDS[lowerFirst] === 1) {
      var rest = body.slice(space).replace(/^\s+/, '');
      var restStart = lead + body.length - rest.length;
      var restSpace = rest.search(/\s/);
      var word = restSpace < 0 ? rest : rest.slice(0, restSpace);

      return { value: value, start: restStart, end: restStart + word.length, current: word, dvarsOnly: true, args: restSpace >= 0 };
    }

    return { value: value, start: lead, end: lead + first.length, current: first, dvarsOnly: false, args: space >= 0 };
  }

  function fuzzy(name, needle) {
    var at = 0;

    for (var i = 0; i < name.length && at < needle.length; i += 1) {
      if (name.charAt(i) === needle.charAt(at)) {
        at += 1;
      }
    }

    return at === needle.length;
  }

  function collect(ctx, mode) {
    var needle = ctx.current.toLowerCase();
    var list = [];

    for (var i = 0; i < names.length; i += 1) {
      var item = names[i];

      if (ctx.dvarsOnly && item.kind !== 'dvar') {
        continue;
      }

      if (mode === 'fuzzy' ? fuzzy(item.lower, needle) : mode === 'prefix' ? item.lower.indexOf(needle) === 0 : item.lower.indexOf(needle) >= 0) {
        list.push(item);
      }
    }

    return list;
  }

  function findMatches(ctx) {
    if (!ctx.current) {
      return [];
    }

    if (!prefixOnly) {
      return collect(ctx, 'fuzzy');
    }

    var found = collect(ctx, 'substring');

    if (found.length > MATCH_LIMIT) {
      var prefixed = collect(ctx, 'prefix');

      if (prefixed.length) {
        found = prefixed;
      }
    }

    return found;
  }

  function exactMatch(ctx) {
    var needle = ctx.current.toLowerCase();

    for (var i = 0; i < matches.length; i += 1) {
      if (matches[i].lower === needle) {
        return matches[i];
      }
    }

    return null;
  }

  function commonPrefix(list) {
    var prefix = list[0].name;

    list.forEach(function (item) {
      var at = 0;

      while (at < prefix.length && at < item.name.length && prefix.charAt(at).toLowerCase() === item.name.charAt(at).toLowerCase()) {
        at += 1;
      }
      prefix = prefix.slice(0, at);
    });

    return prefix;
  }

  function valueFor(item) {
    var entry = values[item.lower];

    return entry && Date.now() - entry.at < VALUE_LIFETIME ? entry.text : '';
  }

  function highlighted(name, needle) {
    var label = document.createElement('span');
    var shown = name.slice(0, NAME_LIMIT);
    var lower = shown.toLowerCase();

    label.className = 'name';

    function part(text, cls) {
      if (!text) {
        return;
      }

      var node = document.createElement(cls ? 'span' : 'span');

      if (cls) {
        node.className = cls;
      }

      node.textContent = text;
      label.appendChild(node);
    }

    if (!needle) {
      part(shown, '');
      return label;
    }

    if (!prefixOnly) {
      var matched = 0;
      var run = '';
      var lit = null;

      for (var i = 0; i < shown.length; i += 1) {
        var hit = matched < needle.length && lower.charAt(i) === needle.charAt(matched);

        if (lit !== null && hit !== lit) {
          part(run, lit ? 'hit' : (matched > 0 ? 'after' : ''));
          run = '';
        }

        if (hit) {
          matched += 1;
        }

        lit = hit;
        run += shown.charAt(i);
      }

      part(run, lit ? 'hit' : (matched > 0 ? 'after' : ''));
      return label;
    }

    var at = lower.indexOf(needle);

    if (at < 0) {
      part(shown, '');
      return label;
    }

    part(shown.slice(0, at), '');
    part(shown.slice(at, at + needle.length), 'hit');
    part(shown.slice(at + needle.length), 'after');

    return label;
  }

  function renderDetail(item) {
    var row = document.createElement('div');

    row.className = 'item detail' + (item.kind === 'cmd' ? ' cmd' : '');
    row.appendChild(highlighted(item.name, ''));
    suggest.appendChild(row);

    if (item.kind === 'cmd') {
      return;
    }

    var info = details[item.lower];
    var value = document.createElement('span');

    value.className = 'value';
    paint(value, info ? info.value : valueFor(item));
    row.appendChild(value);

    if (!info) {
      wantDetail(item);
      return;
    }

    if (info.hasLatched) {
      var latched = document.createElement('div');
      var latchedLabel = document.createElement('span');

      latched.className = 'detail';
      latchedLabel.className = 'label';
      latchedLabel.textContent = '  latched value ';
      latched.appendChild(latchedLabel);
      latched.appendChild(document.createTextNode(info.latched));
      suggest.appendChild(latched);
    }

    var reset = document.createElement('div');
    var resetLabel = document.createElement('span');

    reset.className = 'detail';
    resetLabel.className = 'label';
    resetLabel.textContent = '  default ';
    reset.appendChild(resetLabel);
    reset.appendChild(document.createTextNode(info.reset));
    suggest.appendChild(reset);

    if (info.domain) {
      var domain = document.createElement('div');

      domain.className = 'detail domain';
      domain.textContent = '\n' + filterEnum(info.domain);
      suggest.appendChild(domain);
    }
  }

  function filterEnum(domain) {
    var head = 'Domain is one of the following:';

    if (domain.indexOf(head) !== 0 || !context.args) {
      return domain;
    }

    var typed = input.value.slice(context.end).replace(/^\s+/, '').toLowerCase();

    if (!typed) {
      return domain;
    }

    var kept = domain.split('\n').slice(1).filter(function (line) {
      var colon = line.indexOf(':');

      return line.slice(colon + 1).toLowerCase().indexOf(typed) >= 0;
    }).slice(0, ENUM_LIMIT);

    kept.sort(function (a, b) {
      var x = a.slice(a.indexOf(':') + 1).toLowerCase();
      var y = b.slice(b.indexOf(':') + 1).toLowerCase();

      return x < y ? -1 : x > y ? 1 : 0;
    });

    return [head].concat(kept).join('\n');
  }

  function render() {
    suggest.textContent = '';

    if (!matches.length) {
      suggest.hidden = true;
      return;
    }

    if (matches.length > MATCH_LIMIT) {
      var many = document.createElement('div');

      many.className = 'toomany';
      many.textContent = matches.length + ' matches (too many to show here, press shift+tilde to open full console)';
      suggest.appendChild(many);
      suggest.hidden = false;
      return;
    }

    var exact = exactMatch(context);

    if (matches.length === 1 || (exact && context.args)) {
      renderDetail(exact || matches[0]);
      suggest.hidden = false;
      return;
    }

    var needle = context.current.toLowerCase();

    matches.forEach(function (item, index) {
      var row = document.createElement('div');
      var value = document.createElement('span');

      row.className = 'item' + (item.kind === 'cmd' ? ' cmd' : '') + (index === picked ? ' on' : '');
      row.setAttribute('data-name', item.lower);
      row.appendChild(highlighted(item.name, needle));
      value.className = 'value';

      if (item.kind === 'dvar') {
        paint(value, valueFor(item));
      }

      row.appendChild(value);
      row.addEventListener('mousedown', function (event) {
        event.preventDefault();
        picked = index;
        accept();
      });

      suggest.appendChild(row);
    });

    suggest.hidden = false;
  }

  function wantDetail(item) {
    if (detailWanted[item.lower]) {
      return;
    }

    detailWanted[item.lower] = true;

    fetch('/api/detail?name=' + encodeURIComponent(item.name), { cache: 'no-store' })
      .then(function (response) {
        return response.ok ? response.text() : '';
      })
      .then(function (body) {
        var lines = body.split('\n');
        var info = { domain: '' };

        detailWanted[item.lower] = false;

        if (lines.length < 4) {
          setTimeout(render, DETAIL_RETRY_MS);
          return;
        }

        info.value = lines[0].slice(6);
        info.latched = lines[1].slice(8);
        info.reset = lines[2].slice(6);
        info.hasLatched = lines[3].slice(11) === '1';
        info.domain = lines.slice(4).join('\n').replace(/\s+$/, '');
        details[item.lower] = info;
        setTimeout(function () {
          delete details[item.lower];
        }, VALUE_LIFETIME);
        render();
      })
      .catch(function () {
        detailWanted[item.lower] = false;
        setTimeout(render, DETAIL_RETRY_MS);
      });
  }

  function wantValues() {
    clearTimeout(valueTimer);

    valueTimer = setTimeout(function () {
      var wanted = matches.filter(function (item) {
        return item.kind === 'dvar' && !valueFor(item);
      }).map(function (item) {
        return item.name;
      }).slice(0, VALUE_BATCH);

      if (!wanted.length || matches.length > MATCH_LIMIT) {
        return;
      }

      fetch('/api/values?names=' + encodeURIComponent(wanted.join(',')), { cache: 'no-store' })
        .then(function (response) {
          return response.ok ? response.text() : '';
        })
        .then(function (body) {
          body.split('\n').forEach(function (line) {
            var parts = line.split('\t');

            if (parts.length === 2 && parts[1].charAt(0) === '=') {
              values[parts[0].toLowerCase()] = { text: parts[1].slice(1), at: Date.now() };
            }
          });

          render();
        })
        .catch(function () {});
    }, 160);
  }

  function refresh() {
    context = readContext();
    matches = findMatches(context);
    picked = -1;
    cycleStem = null;
    render();

    if (matches.length && matches.length <= MATCH_LIMIT) {
      wantValues();
    }
  }

  function writeWord(word, spaced) {
    var value = input.value;
    var next = value.slice(0, context.start) + word + (spaced ? ' ' : '') + value.slice(context.end).replace(spaced ? /^\s+/ : /^$/, '');
    var caret = context.start + word.length + (spaced ? 1 : 0);

    input.value = next;
    input.setSelectionRange(caret, caret);
    context.end = context.start + word.length;
  }

  function accept() {
    if (picked < 0 || !matches[picked]) {
      return false;
    }

    writeWord(matches[picked].name, true);
    refresh();
    input.focus();

    return true;
  }

  function cancel() {
    if (cycleStem === null) {
      return false;
    }

    writeWord(cycleStem, false);
    refresh();

    return true;
  }

  function cycle(step) {
    if (matches.length < 2 || matches.length >= MATCH_LIMIT) {
      return;
    }

    if (cycleStem === null) {
      cycleStem = context.current;
    }

    picked = (picked + step + matches.length) % matches.length;
    writeWord(matches[picked].name, false);

    suggest.querySelectorAll('.item').forEach(function (row, index) {
      row.className = row.className.replace(/ on\b/, '') + (index === picked ? ' on' : '');
    });
  }

  function printMatches() {
    var rows = [makeRow(']' + input.value, 0, false)];

    matches.forEach(function (item) {
      rows.push(makeRow('    ' + item.name, 0, false));
    });

    addRows(output, rows);
  }

  function tab(backwards) {
    if (cycleStem !== null) {
      cycle(backwards ? -1 : 1);
      return;
    }

    if (!matches.length) {
      return;
    }

    if (matches.length === 1) {
      writeWord(matches[0].name, true);
      refresh();
      return;
    }

    var common = commonPrefix(matches);

    if (common.length > context.current.length) {
      writeWord(common, false);
      refresh();
      return;
    }

    if (matches.length >= MATCH_LIMIT) {
      printMatches();
      return;
    }

    picked = backwards ? 0 : -1;
    cycle(backwards ? -1 : 1);
  }

  function step(direction) {
    if (!history.length) {
      return;
    }

    if (historyAt < 0) {
      draft = input.value;
    }

    historyAt += direction;

    if (historyAt < 0) {
      historyAt = -1;
      input.value = draft;
    } else {
      historyAt = Math.min(historyAt, history.length - 1);
      input.value = history[history.length - 1 - historyAt];
    }

    var end = input.value.length;

    input.setSelectionRange(end, end);
    refresh();
  }

  function scrollLines(lines) {
    output.scrollTop -= lines * LINE_PX;
  }

  function send(line) {
    fetch('/api/run', {
      method: 'POST',
      headers: { 'X-CoD-x': '1', 'Content-Type': 'text/plain; charset=utf-8' },
      body: line
    })
      .then(function (response) {
        return response.text().then(function (body) {
          if (!response.ok) {
            addRows(output, [makeRow('^1Error: could not send: ' + body, 2, false)]);
          }
        });
      })
      .catch(function () {
        addRows(output, [makeRow('^1Error: could not reach the console', 2, false)]);
      });
  }

  function loadMatchMode() {
    fetch('/api/values?names=con_matchPrefixOnly', { cache: 'no-store' })
      .then(function (response) {
        return response.ok ? response.text() : '';
      })
      .then(function (body) {
        var parts = body.split('\n')[0].split('\t');

        if (parts.length === 2 && parts[1].charAt(0) === '=') {
          prefixOnly = parts[1].slice(1) !== '0';
        }
      })
      .catch(function () {});
  }

  input.addEventListener('input', function () {
    historyAt = -1;
    refresh();
  });

  input.addEventListener('keydown', function (event) {
    var key = event.key;
    var ctrl = event.ctrlKey && !event.altKey;
    var handled = true;

    if (ctrl && key.length === 1) {
      switch (key.toLowerCase()) {
        case 'a':
          input.setSelectionRange(0, 0);
          break;
        case 'e':
          input.setSelectionRange(input.value.length, input.value.length);
          break;
        case 'c':
          if (input.selectionStart !== input.selectionEnd) {
            handled = false;
          } else {
            input.value = '';
            refresh();
          }
          break;
        case 'h':
          var at = input.selectionStart;

          if (at > 0) {
            input.value = input.value.slice(0, at - 1) + input.value.slice(at);
            input.setSelectionRange(at - 1, at - 1);
            refresh();
          }
          break;
        case 'l':
          send('clear');
          break;
        case 'p':
          step(1);
          break;
        case 'n':
          step(-1);
          break;
        default:
          handled = false;
      }
    } else if (key === 'Tab') {
      tab(event.shiftKey);
    } else if (ctrl && key === 'ArrowUp') {
      tab(true);
    } else if (ctrl && key === 'ArrowDown') {
      tab(false);
    } else if (key === 'ArrowUp') {
      step(1);
    } else if (key === 'ArrowDown') {
      step(-1);
    } else if (key === 'PageUp') {
      scrollLines(PAGE_LINES);
    } else if (key === 'PageDown') {
      scrollLines(-PAGE_LINES);
    } else if (ctrl && key === 'Home') {
      output.scrollTop = 0;
    } else if (ctrl && key === 'End') {
      output.scrollTop = output.scrollHeight;
    } else if (key === 'Escape' || key === 'Delete') {
      handled = cancel();
    } else {
      handled = false;
    }

    if (handled) {
      event.preventDefault();
    }
  });

  output.addEventListener('wheel', function (event) {
    event.preventDefault();

    var direction = event.deltaY < 0 ? 1 : -1;

    if (event.shiftKey) {
      step(direction);
    } else {
      scrollLines(direction * (event.ctrlKey ? WHEEL_FAST : WHEEL_LINES));
    }
  }, { passive: false });

  form.addEventListener('submit', function (event) {
    event.preventDefault();

    if (cycleStem !== null && picked >= 0) {
      accept();
      return;
    }

    var line = input.value;

    if (!line.trim()) {
      return;
    }

    history.push(line);

    if (history.length > HISTORY_LIMIT) {
      history.shift();
    }

    historyAt = -1;
    input.value = '';
    refresh();
    send(line);
  });

  output.addEventListener('mouseup', function () {
    if (!String(window.getSelection())) {
      input.focus();
    }
  });

  tabConsole.addEventListener('click', function () {
    switchTab(false);
  });

  tabLogs.addEventListener('click', function () {
    switchTab(true);
  });

  filter.addEventListener('input', applyFilter);

  clear.addEventListener('click', function () {
    logOut.textContent = '';
  });

  fetch('/api/version', { cache: 'no-store' })
    .then(function (response) { return response.text(); })
    .then(function (text) {
      var lines = text.split('\n');
      var version = lines[0];
      if (!version) return;
      document.getElementById('prompt').textContent = 'CoD-x: v' + version + '>';
      document.getElementById('build').textContent = lines[1] || ('Build ' + version + ' orbis');
    })
    .catch(function () {});

  function escapeCode(code) {
    return code.replace(/[\\^$.*+?()[\]{}|-]/g, '\\$&');
  }

  function loadColors() {
    return fetch('/api/colors', { cache: 'no-store' })
      .then(function (response) { return response.text(); })
      .then(function (text) {
        var lines = text.split('\n');
        var colors = {};
        var codes = '';
        lines.forEach(function (line) {
          if (!line) return;
          var code = line.charAt(0);
          var value = line.slice(2) || null;
          colors[code] = value;
          codes += escapeCode(code);
        });
        if (!codes) return;
        COLORS = colors;
        COLOR_PATTERN = new RegExp('\\^([' + codes + '])', 'g');
      })
      .catch(function () {});
  }

  loadNames();
  loadMatchMode();
  setInterval(loadNames, 60000);
  setInterval(loadMatchMode, 5000);
  loadColors().then(poll);
  input.focus();
})();
