var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var weather = require('./weather');
var clay = new Clay(clayConfig, null);

Pebble.addEventListener('ready', function() {
  weather.fetchAndSend();
});

// The watch asks every half hour, and at once when weather is switched on on
// the settings page. A new unit needs no fetch: the watch converts.
Pebble.addEventListener('appmessage', function(e) {
  if (e.payload && e.payload.WeatherRequest) {
    weather.fetchAndSend();
  }
});
