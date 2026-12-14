#!/usr/bin/env python3
"""Restore pre-v5.0.3 driving history on an offline ClioPlay SD card."""
import argparse
from pathlib import Path
import queue
import sys
import threading

base = Path(__file__).resolve().parent
sys.path.insert(0, str((base / 'src' if (base / 'src/tools').is_dir() else base.parent) / 'tools'))
from history_migration import LOCK, migrate

OPTIONS = {
    'keep': 'Keep the fresh start and leave the archive available for later.',
    'history': 'Merge journeys and rebuild destination, chain and stop patterns.',
    'full': 'Also rebuild road pace from complete GPS sessions using the maps on the card.',
    'resume': 'Finish an interrupted import using the staged files.',
    'delete': 'Permanently delete archived driving data. Keep current journeys.',
}
INTRO = ('Start v5.0.3 or later in the car once. After a full shutdown, back up the SD card and '
         'select its top-level folder. Keep the card connected until the operation finishes.')
DETAIL = ('New journeys take priority within the 512-journey limit. Road pace is an estimate. '
          'Weather learning starts fresh. Everything runs locally.')


def gui(initial):
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    window = tk.Tk()
    window.title('ClioPlay • Driving history')
    frame = ttk.Frame(window, padding=20)
    frame.pack(fill='both', expand=True)
    card = tk.StringVar(value=initial or '')
    mode = tk.StringVar(value='keep')
    status = tk.StringVar()
    messages = queue.Queue()
    busy = False

    def label(**kwargs):
        ttk.Label(frame, wraplength=520, justify='left', **kwargs).pack(anchor='w', pady=5)

    def select(choose=True):
        chosen = filedialog.askdirectory(title='Select the SD card', mustexist=True) if choose else None
        if chosen:
            card.set(chosen)
            status.set('')
        interrupted = (Path(card.get())/'clio843'/LOCK).exists()
        mode.set('resume' if interrupted else 'keep')
        for name, button in radios.items():
            button.configure(state='normal' if (name=='resume') == interrupted else 'disabled')

    def poll():
        nonlocal busy
        while not messages.empty():
            kind, msg = messages.get()
            status.set(msg)
            if kind != 'progress':
                busy = False
                for widget in [browse, preview, apply]:
                    widget.configure(state='normal')
                select(False)
                if kind == 'error':
                    messagebox.showerror('Driving history', msg)
                else:
                    messagebox.showinfo('Driving history', msg)
                return
        window.after(100, poll)

    def run(dry):
        nonlocal busy
        path, action = card.get(), mode.get()
        if not path:
            select()
            return
        if not dry and action!='keep':
            if not messagebox.askyesno('Confirm SD card changes', path+'\n\n'+OPTIONS[action],
                                       default='no'):
                return
            if action=='delete' and not messagebox.askyesno(
                    'Delete permanently?', 'This removes the original archived GPS logs and models. Continue?',
                    default='no', icon='warning'):
                return
        def worker():
            lines = []
            def report(line):
                messages.put(('progress', line))
                if not line.endswith('…'):
                    lines.append(line)
            try:
                migrate(path, action, report, dry)
                messages.put(('done', '\n'.join(lines)))
            except Exception as error:
                messages.put(('error', str(error)))
        busy = True
        for widget in [browse, preview, apply, *radios.values()]:
            widget.configure(state='disabled')
        status.set('Checking card…')
        threading.Thread(target=worker).start()
        window.after(100, poll)

    label(text=INTRO)
    browse = ttk.Button(frame, text='Choose SD card…', command=select)
    browse.pack(anchor='w')
    label(textvariable=card)
    radios = {}
    for name, description in OPTIONS.items():
        button = ttk.Radiobutton(frame, text=name.title(), value=name, variable=mode)
        button.pack(anchor='w')
        radios[name] = button
        label(text=description)
    label(text=DETAIL)
    controls = ttk.Frame(frame)
    controls.pack(fill='x')
    preview = ttk.Button(controls, text='Preview', command=lambda:run(True))
    apply = ttk.Button(controls, text='Apply', command=lambda:run(False))
    preview.pack(side='left')
    apply.pack(side='right')
    label(textvariable=status)
    window.protocol('WM_DELETE_WINDOW', lambda: None if busy else window.destroy())
    window.after_idle(lambda:select(not initial))
    window.mainloop()


def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog=INTRO+' '+DETAIL)
    parser.add_argument('--card', help='SD card root folder')
    parser.add_argument('--mode', choices=OPTIONS, help='Run without the graphical wizard')
    parser.add_argument('--dry-run', action='store_true', help='Preview without writing')
    parser.add_argument('--yes', action='store_true', help='Confirm changes')
    parser.add_argument('--confirm-delete', action='store_true', help='Additionally confirm permanent deletion')
    args = parser.parse_args()
    if not args.mode:
        if args.dry_run or args.yes or args.confirm_delete:
            parser.error('Specify --mode with command-line options')
        try:
            gui(args.card)
        except Exception as error:
            parser.exit(1, f'{error}\nFor terminal use, specify --card and --mode. See --help.\n')
        return
    if not args.card:
        parser.error('Specify --card')
    if not args.dry_run and args.mode!='keep':
        if not args.yes or (args.mode=='delete' and not args.confirm_delete):
            parser.error('Changes require --yes. Deletion also requires --confirm-delete.')
    try:
        migrate(args.card,args.mode,dry_run=args.dry_run)
    except Exception as error:
        parser.exit(1, f'Could not complete migration. {error}\n')


if __name__ == '__main__':
    main()
