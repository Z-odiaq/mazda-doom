/* Doom: start page. The game itself runs outside the browser. */
log.addSrcFile("_doomApp.js", "_doom");

function _doomApp(uiaId) {
  baseApp.init(this, uiaId);
}

_doomApp.prototype.appInit = function() {
  this._contextTable = {
    "Start": {
      "sbName": "Doom",
      "template": "DoomTmplt",
      "leftBtnStyle": "goBack",
      "properties": {},
      "templatePath": "apps/_doom/templates/Doom",
      "readyFunction": this._StartContextReady.bind(this)
    }
  };
  this._messageTable = {};
};

_doomApp.prototype._StartContextReady = function() {
  framework.common.setSbDomainIcon("apps/_doom/doom.png");
};

framework.registerAppLoaded("_doom", null, false);
