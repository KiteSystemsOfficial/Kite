// Runs only after a request from Kite, in a new Firefox content sandbox.
const domain = location.hostname;
const service = arguments[0];
if (document.visibilityState !== 'visible') return '';
if (service === 'location') {
    // Observe only the browser location and title. No page text or form data.
    const url = new URL(location.href);
    if (location.href === 'file:///welcome.html') return 'KITEPAGE%0A%0AFirefox%20on%20Kite';
    if (domain.endsWith('whatsapp.com') || url.username || url.password ||
        !['http:','https:'].includes(url.protocol) || location.href.length > 1023)
        return 'KITEPAGE%0A%0AStart';
    const label = (document.title || domain).replace(/[^\x20-\x7e]/g,' ').trim().slice(0,149);
    return 'KITEPAGE'+encodeURIComponent(location.href+'\n\n'+(label || domain));
}
if (service === 'message' || service === 'insert' || service === 'recipient') {
    if (location.origin !== 'https://web.whatsapp.com') return '';
    const active = document.querySelector('#main');
    const heading=active?.querySelector('header span[title]');
    const recipient=(heading?.title||'').trim().replace(/[\r\n\t]/g,' ');
    if (service === 'recipient')
        return 'KITEPAGE'+encodeURIComponent('\n\n'+(recipient || '-'));
    if (!active) return '';
    if (service === 'insert') {
        if (!recipient || recipient !== decodeURIComponent(arguments[2])) return '';
        const editor = active.querySelector('footer [contenteditable=true][role=textbox]');
        if (!editor || editor.innerText.trim()) return '';
        editor.focus();
        // Insert a draft without generating Enter, a button click or a send operation.
        const value = decodeURIComponent(arguments[1]);
        return document.execCommand('insertText',false,value) ? 'DRAFTED' : '';
    }
    const rows = Array.from(active.querySelectorAll('[data-pre-plain-text]'));
    const text = rows.slice(-12).map(row=>row.innerText).join('\n');
    if (!text.trim()) return '';
    return 'KITEPAGE'+encodeURIComponent('\n'+recipient+'\nWhatsApp\nOpen conversation\n'+text.slice(-6000).toWellFormed());
}
if (!['https:','http:'].includes(location.protocol) && location.href!='file:///welcome.html') return '';
if (domain.endsWith('whatsapp.com') || document.querySelector('input[type=password],[contenteditable=true]:focus')) return '';
const url = location.href.split('#')[0].slice(0,1000);
const clean = x=>x.replace(/[\r\n\t]/g,' ').slice(0,150);
const title = clean(document.title);
const query = new URLSearchParams(location.search).get('q');
let first = '', data = '';
if (['duckduckgo.com','www.duckduckgo.com'].includes(domain) && query) {
    let rows = Array.from(document.querySelectorAll('[data-testid=result],article[data-testid],.result__body')).filter(node=>node.getClientRects().length);
    for (let row of rows) {
        const a = row.querySelector('a[data-testid="result-title-a"],h2 a,.result__a');
        if (!a) continue;
        let link = new URL(a.href,document.baseURI);
        if (link.hostname.endsWith('duckduckgo.com') && link.searchParams.has('uddg')) {
            try {link=new URL(link.searchParams.get('uddg'));}catch{continue;}
        }
        if (link.protocol!=='https:' || link.username || link.password || link.port || link.href.length>960)continue;
        if (link.hostname.endsWith('duckduckgo.com') || !link.hostname.includes('.') || !/[a-z]$/i.test(link.hostname))continue;
        first=link.href;
        break;
    }
    data=rows.slice(0,6).map(row=>row.innerText).join('\n');
    if(!data&&document.body&&/verify|select all squares|challenge|not a robot|bots use|captcha/i.test(document.body.innerText)) data='complete the following challenge';
    if(!data)return '';
    data=clean(query)+'\n'+title+'\n'+data;
} else {
    const root=document.querySelector('article')||document.querySelector('main')||document.body;
    const selection=String(window.getSelection()||'').trim();
    const text=selection||(root?root.innerText:'');
    if(!text.trim())return '';
    data=title+'\n'+text;
}
return 'KITEPAGE'+encodeURIComponent(url+'\n'+first+'\n'+(domain||'Kite')+'\n'+data.slice(0,10000).toWellFormed());
