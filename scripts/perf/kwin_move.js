// Temporary KWin script: move only the probe's window to the panel named below.
function move(window) {
    if (!window.normalWindow || window.caption.indexOf("RANLS") < 0 && window.caption.indexOf("Rapfi") < 0) return;
    var target = workspace.screens.find(function (s) { return s.name === "eDP-1"; });
    if (target) workspace.sendClientToScreen(window, target);
}
workspace.windowAdded.connect(move);
