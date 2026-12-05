var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var weather = require('./weather');
var clay = new Clay(clayConfig, null);

Pebble.addEventListener('ready', function() {
  weather.fetchAndSend();
});

// The watch asks again every half hour.
Pebble.addEventListener('appmessage', function(e) {
  if (e.payload && e.payload.WeatherRequest) {
    weather.fetchAndSend();
  }
});

// Clay saves the settings page in its own listener; fetch after it so a new
// unit, or weather just switched on, shows right away.
Pebble.addEventListener('webviewclosed', function(e) {
  if (e && e.response) {
    setTimeout(weather.fetchAndSend, 1000);
  }
});
