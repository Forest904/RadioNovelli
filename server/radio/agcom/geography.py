"""ISTAT regional codes and province abbreviations, 2026 territorial layout."""

REGIONS = {
    "01": ("Piemonte", "AL AT BI CN NO TO VB VC"),
    "02": ("Valle d'Aosta", "AO"),
    "03": ("Lombardia", "BG BS CO CR LC LO MB MI MN PV SO VA"),
    "04": ("Trentino-Alto Adige", "BZ TN"),
    "05": ("Veneto", "BL PD RO TV VE VI VR"),
    "06": ("Friuli-Venezia Giulia", "GO PN TS UD"),
    "07": ("Liguria", "GE IM SP SV"),
    "08": ("Emilia-Romagna", "BO FC FE MO PC PR RA RE RN"),
    "09": ("Toscana", "AR FI GR LI LU MS PI PO PT SI"),
    "10": ("Umbria", "PG TR"),
    "11": ("Marche", "AN AP FM MC PU"),
    "12": ("Lazio", "FR LT RI RM VT"),
    "13": ("Abruzzo", "AQ CH PE TE"),
    "14": ("Molise", "CB IS"),
    "15": ("Campania", "AV BN CE NA SA"),
    "16": ("Puglia", "BA BR BT FG LE TA"),
    "17": ("Basilicata", "MT PZ"),
    "18": ("Calabria", "CZ CS KR RC VV"),
    "19": ("Sicilia", "AG CL CT EN ME PA RG SR TP"),
    "20": ("Sardegna", "CA NU OG OR OT SS SU VS"),
}
PROVINCES = {code: tuple(provinces.split()) for code, (_, provinces) in REGIONS.items()}


def area_name(region, province=""):
    name = REGIONS[region][0]
    return f"{name} / {province}" if province else name
