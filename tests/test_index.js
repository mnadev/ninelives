// Tests for when the phone looks up the weather, in src/pkjs/index.js.
// Run with tests/run.sh (needs Node).
var assert = require('assert');
var fs = require('fs');
var path = require('path');

var listeners = {};
var fetches = 0;
var timers = [];
function fakeRequire(name) {
  if (name === './weather') {
    return { fetchAndSend: function() { fetches++; } };
  }
  if (name === './config') {
    return [];
  }
  if (name === '@rebble/clay') {
    return function Clay() {};
  }
  throw new Error('unexpected require: ' + name);
}
var Pebble = { addEventListener: function(name, listener) { listeners[name] = listener; } };
var source = fs.readFileSync(path.join(__dirname, '..', 'src', 'pkjs', 'index.js'), 'utf8');
new Function('require', 'Pebble', 'setTimeout', source)(fakeRequire, Pebble, function(fn) {
  timers.push(fn);
});

// Runs whatever the code scheduled.
function settle() {
  while (timers.length) {
    timers.shift()();
  }
}

listeners.ready();
settle();
assert.strictEqual(fetches, 1, 'starting up looks the weather up');

listeners.appmessage({ payload: { WeatherRequest: 1 } });
settle();
assert.strictEqual(fetches, 2, 'the watch asking looks it up');

listeners.appmessage({ payload: { StepGoal: 8000 } });
settle();
assert.strictEqual(fetches, 2, 'other messages look nothing up');

// Saving the settings page looks nothing up itself: a new unit shows on the
// watch at once, and turning weather on makes the watch ask.
if (listeners.webviewclosed) {
  listeners.webviewclosed({ response: '{"WeatherOn":{"value":"1"}}' });
}
settle();
assert.strictEqual(fetches, 2, 'saving the settings page leaves asking to the watch');

console.log('index.js: all checks passed');
