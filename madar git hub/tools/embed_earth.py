import base64, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
b = base64.b64encode((root / "web/assets/earth.jpg").read_bytes()).decode()
(root / "web/js/earth_data.js").write_text(
    '// Generated from assets/earth.jpg so the texture also loads when index.html is opened by double-click.\n'
    'window.MADAR_EARTH_DATA = "data:image/jpeg;base64,' + b + '";\n')
print("wrote web/js/earth_data.js")
