module.exports = [
  {
    type: 'heading',
    defaultValue: 'getme for Pebble'
  },
  {
    type: 'section',
    items: [
      {
        type: 'input',
        messageKey: 'getmeUrl',
        label: 'GetMe URL',
        description: 'Full URL to your getme install.',
        attributes: {
          type: 'text',
          placeholder: 'https://example.com/getme/'
        }
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'toggle',
        messageKey: 'quickLaunchVoice',
        label: 'Quick Launch adds an item',
        description: 'When getme is opened with a Quick Launch button, start voice input right away.',
        defaultValue: false
      },
      {
        type: 'toggle',
        messageKey: 'wrapAround',
        label: 'Wrap-around scrolling',
        description: 'Scrolling past the top or bottom of the list jumps to the other end.',
        defaultValue: true
      },
      {
        type: 'toggle',
        messageKey: 'largerFont',
        label: 'Larger text',
        description: 'Show list items in a bigger font.',
        defaultValue: false
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
