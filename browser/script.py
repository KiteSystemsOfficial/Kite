"""Quote the reviewed content script for a fixed WebDriver request."""
import json
from pathlib import Path
root=Path(__file__).resolve().parent
js=(root/'page.js').read_text()
(root/'script.h').write_text('#define PAGE_SCRIPT '+json.dumps(json.dumps(js))+'\n')
