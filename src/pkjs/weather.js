// Looks up the weather and today's sunrise and sunset at the phone's location
// on Open-Meteo, and sends them to the watch.

// The conditions the watch draws, numbered as in its WeatherCondition.
var UNKNOWN = 0;
var CLEAR = 1;
var PARTLY_CLOUDY = 2;
var CLOUDY = 3;
var FOG = 4;
var RAIN = 5;
var SNOW = 6;
var STORM = 7;

function conditionFromWmo(code) {
  if (code === 0) {
    return CLEAR;
  }
  if (code === 1 || code === 2) {
    return PARTLY_CLOUDY;
  }
  if (code === 3) {
    return CLOUDY;
  }
  if (code === 45 || code === 48) {
    return FOG;
  }
  if ((code >= 51 && code <= 57) || (code >= 61 && code <= 67) || (code >= 80 && code <= 82)) {
    return RAIN;
  }
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) {
    return SNOW;
  }
  if (code >= 95 && code <= 99) {
    return STORM;
  }
  return UNKNOWN;
}

// 1 (°F) for US English, otherwise 0 (°C).
function defaultUnit(language) {
  return typeof language === 'string' && /^en-us/i.test(language) ? 1 : 0;
}

// The unit picked on the settings page, or the default until one is picked.
function effectiveUnit(saved, language) {
  if (saved && saved.TempUnit !== undefined && saved.TempUnit !== null && saved.TempUnit !== '') {
    return Number(saved.TempUnit) === 1 ? 1 : 0;
  }
  return defaultUnit(language);
}

// About a kilometre: close enough for the weather, vague enough to share.
function roundCoord(x) {
  return Math.round(x * 100) / 100;
}

function forecastUrl(lat, lon) {
  return 'https://api.open-meteo.com/v1/forecast?latitude=' + lat + '&longitude=' + lon +
    '&current=temperature_2m,weather_code&daily=sunrise,sunset&forecast_days=1' +
    '&timeformat=unixtime&timezone=auto';
}

function isNumber(value) {
  return typeof value === 'number' && isFinite(value);
}

// Missing sun times (polar days and nights) go as 0, which the watch treats
// as unknown while still showing the weather.
function firstTime(list) {
  return list && isNumber(list[0]) ? list[0] : 0;
}

function messageFromForecast(json, unit) {
  var current = json && json.current;
  if (!current || !isNumber(current.temperature_2m) || !isNumber(current.weather_code)) {
    return null;
  }
  var daily = json.daily || {};
  return {
    WeatherTemp: Math.round(current.temperature_2m * 10),
    WeatherCondition: conditionFromWmo(current.weather_code),
    Sunrise: firstTime(daily.sunrise),
    Sunset: firstTime(daily.sunset),
    TempUnit: unit
  };
}

// Clay keeps the saved settings page values here, as strings.
function savedSettings() {
  try {
    return JSON.parse(localStorage.getItem('clay-settings')) || null;
  } catch (e) {
    return null;
  }
}

function sendForecast(json, saved) {
  var message = messageFromForecast(json, effectiveUnit(saved, navigator.language));
  if (!message) {
    console.log('Weather: the response had no current weather');
    return;
  }
  Pebble.sendAppMessage(message, function() {
    console.log('Weather: sent ' + JSON.stringify(message));
  }, function(error) {
    console.log('Weather: sending failed ' + JSON.stringify(error));
  });
}

function fetchAndSend() {
  var saved = savedSettings();
  if (saved && String(saved.WeatherOn) === '0') {
    return;
  }
  if (typeof navigator === 'undefined' || !navigator.geolocation) {
    console.log('Weather: no location service on this phone');
    return;
  }
  navigator.geolocation.getCurrentPosition(function(position) {
    var request = new XMLHttpRequest();
    request.onload = function() {
      if (request.status !== 200) {
        console.log('Weather: Open-Meteo answered ' + request.status);
        return;
      }
      var json;
      try {
        json = JSON.parse(request.responseText);
      } catch (e) {
        console.log('Weather: unreadable response');
        return;
      }
      sendForecast(json, saved);
    };
    request.onerror = function() {
      console.log('Weather: request failed');
    };
    // Rather than wait on a dead connection; the watch asks again in ten minutes.
    request.timeout = 15000;
    request.ontimeout = function() {
      console.log('Weather: Open-Meteo took too long');
    };
    request.open('GET', forecastUrl(roundCoord(position.coords.latitude),
                                    roundCoord(position.coords.longitude)));
    request.send();
  }, function(error) {
    console.log('Weather: no location (' + (error && error.message) + ')');
  }, { timeout: 15000, maximumAge: 30 * 60 * 1000 });
}

module.exports = {
  conditionFromWmo: conditionFromWmo,
  defaultUnit: defaultUnit,
  effectiveUnit: effectiveUnit,
  roundCoord: roundCoord,
  forecastUrl: forecastUrl,
  messageFromForecast: messageFromForecast,
  fetchAndSend: fetchAndSend
};
