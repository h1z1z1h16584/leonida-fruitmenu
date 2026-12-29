#!/usr/bin/env python3
"""Phone remote for OpenLeonidaMenu (its HTTP API on the console)."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../sdk/layout'))
from phonekit import App, look
from phonekit.ui import LP, bind_text, stack

app = App(author='you', name='Leonida', slug='leonida', glyph='APP_ICON_AI_ASSISTANT_SMALL',
          version='0.1', description='Control OpenLeonidaMenu from the phone', **look.app_args())
look.use(app, {0: 'Leonida', 1: 'Change'})

status = app.text('status')
picked = app.text('picked')
rows = [app.text('row%d' % i) for i in range(6)]


def cell(name, label, ev=None, slot=None, **kw):
    return look.cell(name, label, ev=ev, value_binding=bind_text(slot) if slot else None, **kw)


@app.screen
def home():
    items = [cell('ROW_%d' % i, str(i + 1), 'LEO_ROW%d' % i, rows[i]) for i in range(6)]
    nav = [cell('ROW_More', 'More rows', 'LEO_MORE'), cell('ROW_Up', 'Back / refresh', 'LEO_UP', status, sep=False)]
    return stack('STACK_Home', [look.group('Menu', items), look.group('', nav)], LP(), padding=0)


@app.page(1)
def change():
    g = look.group('Change', [
        cell('ROW_Picked', 'Value', slot=picked, focus=False),
        cell('ROW_Plus', 'Increase / next', 'LEO_PLUS'),
        cell('ROW_Minus', 'Decrease / previous', 'LEO_MINUS'),
        cell('ROW_Press', 'Press', 'LEO_PRESS'),
        cell('ROW_Done', 'Done', 'LEO_DONE', sep=False),
    ])
    return stack('STACK_Change', [g], LP(), padding=0)


if __name__ == '__main__':
    app.main()
