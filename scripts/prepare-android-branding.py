#!/usr/bin/env python3
"""Stage optional personal title artwork; never download or redistribute game art."""
from pathlib import Path
import shutil
root = Path(__file__).resolve().parents[1]
source = root / 'local_assets/branding/colosseum-logo.png'
out = root / 'android/app/build/generated/branding/drawable'
out.mkdir(parents=True, exist_ok=True)
for name in ('personal_colosseum_logo.png', 'ic_launcher_art.xml'):
    (out / name).unlink(missing_ok=True)
if source.is_file():
    shutil.copyfile(source, out / 'personal_colosseum_logo.png')
    (out / 'ic_launcher_art.xml').write_text('''<layer-list xmlns:android="http://schemas.android.com/apk/res/android">
    <item android:drawable="@drawable/ic_colosseum_backplate" />
    <item android:left="19dp" android:right="19dp" android:top="39dp" android:bottom="39dp">
        <bitmap android:src="@drawable/personal_colosseum_logo" android:gravity="fill" android:filter="true" />
    </item>
</layer-list>
''')
    print('Personal Colosseum title icon staged (artwork excluded from source control).')
else:
    (out / 'ic_launcher_art.xml').write_text('<layer-list xmlns:android="http://schemas.android.com/apk/res/android"><item android:drawable="@drawable/ic_pda_foreground" /></layer-list>')
    print('Using source-only PDA icon; optional personal artwork is absent.')
