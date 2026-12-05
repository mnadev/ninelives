function formatSteps(steps) {
  return String(steps).replace(/\B(?=(\d{3})+(?!\d))/g, ',');
}

function goalOptions() {
  var options = [{ value: '0', label: 'Smart: adapts to you' }];
  var goals = [];
  for (var steps = 2000; steps <= 12000; steps += 500) {
    goals.push(steps);
  }
  goals.push(13000, 14000, 15000, 17500, 20000, 25000, 30000);
  goals.forEach(function(steps) {
    options.push({ value: String(steps), label: formatSteps(steps) + ' steps' });
  });
  return options;
}

function hourLabel(hour) {
  if (hour === 0 || hour === 24) {
    return '12 AM (midnight)';
  }
  if (hour === 12) {
    return '12 PM (noon)';
  }
  return (hour % 12) + (hour < 12 ? ' AM' : ' PM');
}

function hourOptions(first, last) {
  var options = [];
  for (var hour = first; hour <= last; hour++) {
    options.push({ value: String(hour), label: hourLabel(hour) });
  }
  return options;
}

module.exports = [
  {
    type: 'heading',
    defaultValue: 'NineLives'
  },
  {
    type: 'text',
    defaultValue: 'Keep your cats alive by walking. Each day you hit your goal, a new cat '
      + 'joins you (up to 3). Each day you miss it, one leaves. If they all go, walk '
      + '1,000 steps to bring one back.'
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Goal'
      },
      {
        type: 'select',
        messageKey: 'StepGoal',
        defaultValue: '0',
        label: 'Daily step goal',
        description: 'Smart starts a little under your typical day, with weekends counted '
          + 'separately. Each day you hit it, the next asks 5% more; each miss eases it back. '
          + 'A ▲ or ▼ next to the goal on your watch means it moved since yesterday.',
        options: goalOptions()
      },
      {
        type: 'select',
        messageKey: 'Difficulty',
        defaultValue: '1',
        label: 'Difficulty',
        options: [
          { value: '1', label: 'Strict: miss the goal, lose a cat' },
          { value: '0', label: 'Forgiving: half the goal keeps them safe' }
        ]
      },
      {
        type: 'select',
        messageKey: 'Paused',
        defaultValue: '0',
        label: 'Take a break',
        description: 'For holidays and sick days. While a break is on, no cat leaves or joins '
          + 'and your streak waits for you. It spares the day you switch it on; the day you '
          + 'switch it off counts again.',
        options: [
          { value: '0', label: 'Off' },
          { value: '1', label: 'On' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Cats'
      },
      {
        type: 'select',
        messageKey: 'CatBreed',
        defaultValue: '0',
        label: 'Your first cat',
        description: 'Cats you earn after that are the next breeds in the list.',
        options: [
          { value: '0', label: 'Orange tabby' },
          { value: '1', label: 'Tuxedo' },
          { value: '2', label: 'Siamese' },
          { value: '3', label: 'Void (black)' }
        ]
      },
      {
        type: 'select',
        messageKey: 'Animation',
        defaultValue: '1',
        label: 'Playtime',
        description: 'Every minute your cats play for a few seconds. Turning it off saves a '
          + 'little battery; a flick of the wrist still wakes them.',
        options: [
          { value: '1', label: 'Every minute' },
          { value: '0', label: 'Only when I flick my wrist' }
        ]
      },
      {
        type: 'select',
        messageKey: 'BatterySaver',
        defaultValue: '1',
        label: 'Battery saver',
        description: 'While it saves battery, your cats skip their play every minute (a flick '
          + 'still wakes them) and the weather is checked every 2 hours instead of every 30 '
          + 'minutes.',
        options: [
          { value: '1', label: 'When the battery is low (20% or less)' },
          { value: '2', label: 'Always' },
          { value: '0', label: 'Off' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Active hours'
      },
      {
        type: 'text',
        defaultValue: 'Your cats expect your steps to be spread across these hours, and get '
          + 'restless when you fall behind. Before the first hour they just relax. Hours can '
          + 'run past midnight for night shifts, like 10 PM until 6 AM.'
      },
      {
        type: 'select',
        messageKey: 'ActiveStart',
        defaultValue: '8',
        label: 'From',
        options: hourOptions(0, 23)
      },
      {
        type: 'select',
        messageKey: 'ActiveEnd',
        defaultValue: '22',
        label: 'Until',
        options: hourOptions(1, 24)
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Weather'
      },
      {
        type: 'select',
        messageKey: 'WeatherOn',
        defaultValue: '1',
        label: 'Real weather',
        description: 'Shows the real weather and moves sunrise and sunset to your location\'s '
          + 'times.',
        options: [
          { value: '1', label: 'On' },
          { value: '0', label: 'Off' }
        ]
      },
      {
        type: 'select',
        messageKey: 'TempUnit',
        defaultValue: String(require('./weather').defaultUnit(
          typeof navigator !== 'undefined' ? navigator.language : undefined)),
        label: 'Temperature',
        options: [
          { value: '0', label: '°C' },
          { value: '1', label: '°F' }
        ]
      },
      {
        type: 'text',
        defaultValue: 'Your phone\'s location is sent to Open-Meteo to look up the weather. '
          + 'Weather data by Open-Meteo.com (CC BY 4.0).'
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Heart rate'
      },
      {
        type: 'select',
        messageKey: 'HeartRate',
        defaultValue: '1',
        label: 'Beside the date',
        description: 'On watches that measure it, your latest heart rate shows beside the date '
          + 'while it\'s less than 15 minutes old. NineLives never asks for extra readings.',
        options: [
          { value: '1', label: 'Show' },
          { value: '0', label: 'Hide' }
        ]
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
