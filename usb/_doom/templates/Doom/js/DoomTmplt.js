log.addSrcFile('DoomTmplt.js', 'doom');

function DoomTmplt(uiaId, parentDiv, templateID, controlProperties) {
  this.templateName = 'DoomTmplt';
  this.onScreenClass = 'DoomTmplt';
  this.properties = {
    "statusBarVisible": true,
    "leftButtonVisible": false,
    "rightChromeVisible": false,
    "hasActivePanel": false,
    "isDialog": false
  };
  this.divElt = document.createElement('div');
  this.divElt.id = templateID;
  this.divElt.className = 'TemplateWithStatusLeft DoomTmplt';
  this.divElt.innerHTML =
    '<div class="dmPanel">' +
    '<div class="dmHead">Checking...</div>' +
    '<div class="dmHint"></div>' +
    '<div class="dmRow"><span>Move, turn</span>Drag on the picture, or push the knob</div>' +
    '<div class="dmRow"><span>Fire, select</span>FIRE, or press the knob</div>' +
    '<div class="dmRow"><span>Open doors</span>USE, a short tap, or the NAV button</div>' +
    '<div class="dmRow"><span>Change gun</span>GUN, or turn the knob</div>' +
    '<div class="dmRow"><span>Menu, leave</span>MENU or the back button, EXIT or HOME</div>' +
    '<div class="dmBtn">Play</div>' +
    '</div>';
  parentDiv.appendChild(this.divElt);
  this.head = this.divElt.querySelector('.dmHead');
  this.hint = this.divElt.querySelector('.dmHint');
  this.ws = null;
  this.closed = false;
  var self = this;
  this.divElt.querySelector('.dmBtn').addEventListener('click', function() { self.play(); }, false);
  this.connect();
  this.timer = window.setInterval(function() { self.poll(); }, 3000);
}

DoomTmplt.prototype.connect = function() {
  var self = this;
  try {
    var ws = new WebSocket('ws://127.0.0.1:9995/');
    this.ws = ws;
    ws.onopen = function() { self.poll(); };
    ws.onmessage = function(e) {
      var m = /^DOOMSTATUS (\w+)/.exec(String(e.data));
      if (m && !self.closed) self.show(m[1]);
    };
    ws.onclose = function() { if (self.ws === ws) self.ws = null; };
  } catch (err) {
    this.ws = null;
  }
};

DoomTmplt.prototype.send = function(cmd) {
  if (!this.ws || this.ws.readyState !== 1) return false;
  this.ws.send(cmd + '\n');
  return true;
};

DoomTmplt.prototype.poll = function() {
  if (this.closed) return;
  if (!this.ws) this.connect();
  else this.send('status');
};

DoomTmplt.prototype.show = function(s) {
  var t = {
    ready: ['Ready to play', 'The game closes when the car moves.'],
    running: ['Doom is running', ''],
    moving: ['Only while parked', 'Stop the car to play.'],
    stopped: ['Doom is closed', '']
  }[s];
  if (!t) return;
  this.head.textContent = t[0];
  this.hint.textContent = t[1];
};

DoomTmplt.prototype.play = function() {
  this.head.textContent = this.send('start') ? 'Starting...' : 'No answer from the car, try again';
  this.hint.textContent = '';
};

DoomTmplt.prototype.handleControllerEvent = function(eventID) {
  if (eventID === 'select') {
    this.play();
    return 'consumed';
  }
  return 'giveFocusLeft';
};

DoomTmplt.prototype.cleanUp = function() {
  this.closed = true;
  window.clearInterval(this.timer);
  this.send('stop');
  if (this.ws) this.ws.close();
};

framework.registerTmpltLoaded('DoomTmplt');
