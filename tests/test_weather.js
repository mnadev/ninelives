// Tests for the phone-side weather code in src/pkjs/weather.js.
// Run with tests/run.sh (needs Node).
var assert = require('assert');
var weather = require('../src/pkjs/weather.js');

[[0, 1], [1, 2], [2, 2], [3, 3], [45, 4], [48, 4], [51, 5], [57, 5], [61, 5], [67, 5],
 [80, 5], [82, 5], [71, 6], [77, 6], [85, 6], [86, 6], [95, 7], [96, 7], [99, 7],
 [4, 0], [100, 0]].forEach(function(c) {
  assert.strictEqual(weather.conditionFromWmo(c[0]), c[1], 'WMO ' + c[0]);
});

assert.strictEqual(weather.defaultUnit('en-US'), 1);
assert.strictEqual(weather.defaultUnit('en-us'), 1);
assert.strictEqual(weather.defaultUnit('en-GB'), 0);
assert.strictEqual(weather.defaultUnit('fr-FR'), 0);
assert.strictEqual(weather.defaultUnit(undefined), 0);
assert.strictEqual(weather.effectiveUnit({ TempUnit: '1' }, 'fr-FR'), 1);
assert.strictEqual(weather.effectiveUnit({ TempUnit: '0' }, 'en-US'), 0);
assert.strictEqual(weather.effectiveUnit({}, 'en-US'), 1);
assert.strictEqual(weather.effectiveUnit(null, undefined), 0);

assert.strictEqual(weather.roundCoord(51.49349), 51.49);
assert.strictEqual(weather.roundCoord(-0.13172913), -0.13);
assert.strictEqual(weather.forecastUrl(51.49, -0.13),
  'https://api.open-meteo.com/v1/forecast?latitude=51.49&longitude=-0.13' +
  '&current=temperature_2m,weather_code&daily=sunrise,sunset&forecast_days=1' +
  '&timeformat=unixtime&timezone=auto');

assert.deepStrictEqual(weather.messageFromForecast({
  current: { temperature_2m: 9.7, weather_code: 61 },
  daily: { sunrise: [1796456945], sunset: [1796485978] }
}, 1), { WeatherTemp: 97, WeatherCondition: 5, Sunrise: 1796456945, Sunset: 1796485978, TempUnit: 1 });
assert.deepStrictEqual(weather.messageFromForecast({
  current: { temperature_2m: -2.04, weather_code: 73 }
}, 0), { WeatherTemp: -20, WeatherCondition: 6, Sunrise: 0, Sunset: 0, TempUnit: 0 });
assert.strictEqual(weather.messageFromForecast({}, 0), null);
assert.strictEqual(weather.messageFromForecast({ current: { weather_code: 3 } }, 0), null);

// Node 21+ has its own read-only navigator, so replace the property itself.
function setNavigator(fake) {
  Object.defineProperty(global, 'navigator', { value: fake, configurable: true, writable: true });
}

// Refused location sends nothing.
var sent = [];
global.Pebble = { sendAppMessage: function(m) { sent.push(m); } };
global.localStorage = { getItem: function() { return null; } };
setNavigator({ language: 'en-US', geolocation: {
  getCurrentPosition: function(ok, err) { err({ code: 1, message: 'denied' }); } } });
weather.fetchAndSend();
assert.strictEqual(sent.length, 0);

// A phone without geolocation sends nothing either, and doesn't throw.
setNavigator({ language: 'en-US' });
weather.fetchAndSend();
assert.strictEqual(sent.length, 0);

// Weather off never asks for location.
var asked = 0;
setNavigator({ language: 'en-US', geolocation: { getCurrentPosition: function() { asked++; } } });
global.localStorage = { getItem: function() { return JSON.stringify({ WeatherOn: '0' }); } };
weather.fetchAndSend();
assert.strictEqual(asked, 0);

// Open-Meteo never answering: the request gives up, sends nothing, and says so.
var requests = [];
global.XMLHttpRequest = function() { requests.push(this); };
global.XMLHttpRequest.prototype.open = function() {};
global.XMLHttpRequest.prototype.send = function() {};
global.localStorage = { getItem: function() { return null; } };
setNavigator({ language: 'en-US', geolocation: {
  getCurrentPosition: function(ok) { ok({ coords: { latitude: 51.5, longitude: -0.13 } }); } } });
sent = [];
weather.fetchAndSend();
assert.strictEqual(requests.length, 1);
assert.ok(requests[0].timeout > 0, 'the request gives up after a while');
var logged = [];
var realLog = console.log;
console.log = function(line) { logged.push(line); };
requests[0].ontimeout();
console.log = realLog;
assert.strictEqual(sent.length, 0);
assert.deepStrictEqual(logged, ['Weather: Open-Meteo took too long']);

console.log('weather.js: all checks passed');
