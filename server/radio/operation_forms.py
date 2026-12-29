from io import BytesIO

from django import forms
from django.contrib.auth.models import User
from django.contrib.auth.validators import UnicodeUsernameValidator
from PIL import Image

from . import editorial
from .access import validate_for_role
from .editorial_v1 import VOCAB
from .models import DirectoryStation, Station, Stream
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

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        if self["kind"].value() != "fm":
            self.fields["genre"].widget.attrs["hidden"] = True

    def sections(self):
        for title, keys, web in [
            ("Identità", ("kind", "name", "thumbnail", "website", "aliases"), False),
            ("Provenienza", ("country", "region", "city", "language"), False),
            ("Copertura e programmazione", ("coverage", "program_type", "decade"), True),
            ("Esperienza di ascolto", ("mood", "activity"), True),
            ("Genere", ("genre",), False),
            ("Radio FM", ("frequencies_khz", "pi"), False),
        ]:
            yield title, [self[key] for key in keys if key in self.fields], web

    def clean(self):
        data = super().clean()
        if data.get("kind") == "fm":
            for key in VOCAB:
                data[key] = getattr(self.instance, key)
        return data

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


class DirectoryReviewForm(forms.ModelForm):
    observed_url = forms.URLField(widget=forms.HiddenInput, required=False, max_length=2048)
    confirm_review = forms.BooleanField(required=False, label="Registra esito per questo URL")

    class Meta:
        model = DirectoryStation
        fields = ("review",)
        labels = {"review": "Esito"}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        current_url = self.instance.resolved_url or self.instance.url
        self.initial["observed_url"] = current_url
        self.initial["confirm_review"] = True
        if not self.instance.review or self.instance.reviewed_url != current_url:
            self.initial["review"] = "fluid"

    def clean(self):
        data = super().clean()
        if data.get("confirm_review"):
            current_url = self.instance.resolved_url or self.instance.url
            if data.get("observed_url") != current_url or not data.get("review"):
                raise forms.ValidationError("Lo stream è cambiato o manca l’esito. Ripeti la verifica.")
        elif "review" in self.changed_data:
            raise forms.ValidationError("Conferma la registrazione dell’esito.")
        return data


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
