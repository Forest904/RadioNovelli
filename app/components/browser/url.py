"""URL/search policy shared by the browser bridge and its offline checks."""
from urllib.parse import quote, urlsplit


def navigation(text):
    text = text.strip()
    if not text or len(text.encode('utf-8')) > 2048:
        raise ValueError('Inserisci un indirizzo o una ricerca (massimo 2048 byte).')
    if any(ord(c) < 32 or ord(c) == 127 for c in text):
        raise ValueError('Caratteri di controllo non ammessi.')
    lower = text.lower()
    if lower.startswith(('https://', 'http://')):
        parsed = urlsplit(text)
        if not parsed.hostname or parsed.username is not None or parsed.password is not None:
            raise ValueError('Indirizzo non valido o credenziali nell’indirizzo.')
        try:
            parsed.port
        except ValueError as exc:
            raise ValueError('Porta non valida.') from exc
        return text
    if '://' in text or lower.startswith(('javascript:', 'data:', 'file:', 'chrome:', 'about:', 'blob:')):
        raise ValueError('Sono ammessi solo indirizzi HTTP e HTTPS.')
    if not any(c.isspace() for c in text) and ('.' in text.split('/')[0] or text.startswith('localhost')):
        return navigation('https://' + text)
    return 'https://www.bing.com/search?q=' + quote(text, safe='')
