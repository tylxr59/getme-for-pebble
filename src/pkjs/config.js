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
        label: 'getme URL',
        description: 'The address you open getme at in a browser.',
        attributes: {
          type: 'url',
          placeholder: 'https://list.example.com/',
          autocapitalize: 'off',
          autocorrect: 'off'
        }
      },
      {
        type: 'input',
        messageKey: 'getmeToken',
        label: 'API token',
        description: 'Needed if your getme requires sign-in. Create one in getme under Settings → API tokens. Leave it blank for an open list.',
        attributes: {
          type: 'password',
          placeholder: 'getme_…',
          autocapitalize: 'off',
          autocorrect: 'off'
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
