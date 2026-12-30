from io import BytesIO

from django import forms
from django.contrib.auth.models import User
from django.contrib.auth.validators import UnicodeUsernameValidator
from PIL import Image

from . import editorial
from .access import validate_for_role
from .editorial_v1 import VOCAB
from .models import Station, Stream
from .roles import assigned_role


class LogoField(forms.ImageField):
    def clean(self, data, initial=None):
        upload = super().clean(data, initial)
        if upload:
            try:
                with Image.open(upload) as image:
                    image.thumbnail((192, 192))
                    out = BytesIO()
                    image.convert("RGBA").save(out, "PNG")
                    return out.getvalue()
            except (OSError, ValueError, Image.DecompressionBombError) as exc:
                raise forms.ValidationError("Impossibile leggere l’immagine.") from exc
        return None


class LogoForm(forms.Form):
    thumbnail = LogoField(label="File immagine")


def selection(key, label):
    return forms.MultipleChoiceField(label=label, choices=VOCAB[key].items(), required=False,
                                     widget=forms.CheckboxSelectMultiple)


class StationForm(forms.ModelForm):
    program_type = selection("program_type", "Programmazione")
    decade = selection("decade", "Decenni musicali")
    mood = selection("mood", "Atmosfera")
    activity = selection("activity", "Attività di ascolto")
    thumbnail = LogoField(label="Logo", required=False)

    class Meta:
        model = Station
        fields = (
            "kind", "name", "country", "region", "city", "language", "genre",
            "website", "aliases", "frequencies_khz", "pi", "source", "rights", *VOCAB,
        )
        labels = {
            "kind": "Tipo", "name": "Nome", "country": "Paese", "region": "Regione",
            "city": "Città", "language": "Lingua", "genre": "Genere", "website": "Sito",
            "aliases": "Alias", "frequencies_khz": "Frequenze FM (kHz)",
            "source": "Fonte", "rights": "Diritti", "coverage": "Copertura geografica",
        }
        help_texts = {
            "aliases": 'Elenco JSON, per esempio ["R4G", "Radio4G"].',
            "frequencies_khz": "Elenco JSON, per esempio [101500].",
        }

    def __init__(self, *args, fixed_kind=None, **kwargs):
        super().__init__(*args, **kwargs)
        if fixed_kind:
            self.fields["kind"].disabled = True
            self.initial["kind"] = fixed_kind
            self.fields["kind"].widget = forms.HiddenInput()
            if fixed_kind == "web":
                self.fields["country"].help_text = "Cerca il nome del Paese o il codice di due lettere, ad esempio IT."
                self.fields["region"].widget.attrs["list"] = "regions"
                for key in ("source", "rights", "aliases", "coverage", "frequencies_khz", "pi"):
                    del self.fields[key]
        if self["kind"].value() != "fm":
            self.fields["genre"].widget.attrs["hidden"] = True

    def sections(self):
        if self["kind"].value() == "web":
            sections = [
                ("Identità", ("name", "thumbnail", "website", "country", "region", "city")),
                ("Contenuti", ("genre", "language", "program_type", "decade", "mood", "activity")),
            ]
        else:
            sections = [
                ("Identità", ("name", "thumbnail", "website", "aliases")),
                ("Provenienza", ("country", "region", "city", "language")),
                ("Genere", ("genre",)),
                ("Radio FM", ("frequencies_khz", "pi")),
            ]
        for title, keys in sections:
            yield title, [self[key] for key in keys if key in self.fields]

    def clean(self):
        data = super().clean()
        if data.get("kind") == "fm":
            for key in VOCAB:
                data[key] = getattr(self.instance, key)
        return data

    def clean_country(self):
        country = self.cleaned_data["country"]
        if self.cleaned_data.get("kind") == "web":
            if len(country) != 2 or not country.isascii() or not country.isalpha():
                raise forms.ValidationError("Indica il codice del Paese, ad esempio IT.")
            return country.upper()
        return country

    def clean_genre(self):
        value = self.cleaned_data["genre"]
        if self.cleaned_data.get("kind") == "web":
            return editorial.checked_genres(value, self.instance.genre if self.instance.kind == "web" else "")
        return value

    def clean_thumbnail(self):
        logo = self.cleaned_data.get("thumbnail")
        if logo:
            self.instance.logo = logo
        return logo


class StreamFormSet(forms.BaseInlineFormSet):
    def add_fields(self, form, index):
        super().add_fields(form, index)
        if self.instance.kind == "web":
            form.fields["priority"].disabled = True
            if not form.instance.pk:
                last = (self.instance.streams.order_by("-priority").values_list("priority", flat=True).first()
                        if self.instance.pk else None)
                form.initial["priority"] = 0 if last is None else last + 1

    def save_existing(self, form, instance, commit=True):
        if "url" in form.changed_data:
            instance.resolved_url = ""
            instance.reachable = None
            instance.checked_at = None
            instance.directory_approved_url = ""
        return super().save_existing(form, instance, commit)


StreamsForm = forms.inlineformset_factory(
    Station, Stream, fields=("url", "priority", "codec", "bitrate"),
    labels={"priority": "Priorità"}, formset=StreamFormSet, extra=1, validate_max=True,
)


class AccountForm(forms.Form):
    username = forms.CharField(label="Nome utente", max_length=150, validators=[UnicodeUsernameValidator()])
    portal_role = forms.ChoiceField(
        label="Ruolo", choices=(("user", "User"), ("staff", "Staff"), ("admin", "Admin"))
    )
    is_active = forms.BooleanField(label="Attivo", required=False)
    password = forms.CharField(label="Nuova password", widget=forms.PasswordInput, strip=False, required=False)
    confirmation = forms.CharField(label="Ripeti la password", widget=forms.PasswordInput, strip=False, required=False)

    def __init__(self, *args, target=None, **kwargs):
        initial = {"portal_role": "user", "is_active": True}
        if target:
            initial.update(username=target.username, portal_role=assigned_role(target), is_active=target.is_active)
        super().__init__(*args, initial=initial, **kwargs)
        self.target = target
        if target:
            self.fields["password"].help_text = "Lascia vuoto per conservare la password."

    def clean_username(self):
        username = User.normalize_username(self.cleaned_data["username"])
        users = User.objects.filter(username=username)
        if self.target:
            users = users.exclude(pk=self.target.pk)
        if users.exists():
            raise forms.ValidationError("Nome utente già in uso.")
        return username

    def clean(self):
        data = super().clean()
        password = data.get("password")
        if not password and not self.target:
            self.add_error("password", "Inserisci una password.")
        if password != data.get("confirmation"):
            self.add_error("confirmation", "Le password non coincidono.")
        if password and data.get("portal_role") and data.get("username"):
            try:
                validate_for_role(password, User(username=data["username"]), data["portal_role"])
            except forms.ValidationError as exc:
                self.add_error("password", exc)
        return data
