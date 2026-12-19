from django.db import migrations, models


def seed(apps, schema_editor):
    alias = schema_editor.connection.alias
    apps.get_model("radio", "AudDAttempts").objects.using(alias).get_or_create(pk=1)
    groups = apps.get_model("auth", "Group").objects.using(alias)
    types = apps.get_model("contenttypes", "ContentType").objects.using(alias)
    permissions = apps.get_model("auth", "Permission").objects.using(alias)
    staff, _ = groups.get_or_create(name="Radio4G Staff")
    for model, actions in {
        "station": ("view", "add", "change"),
        "stream": ("view", "add", "change", "delete"),
        "directorystation": ("view", "change"),
    }.items():
        content_type, _ = types.get_or_create(app_label="radio", model=model)
        for action in actions:
            permission, _ = permissions.get_or_create(
                content_type=content_type, codename=f"{action}_{model}",
                defaults={"name": f"Can {action} {model}"},
            )
            staff.permissions.add(permission)


class Migration(migrations.Migration):
    dependencies = [
        ("radio", "0014_support_report"),
        ("auth", "0012_alter_user_first_name_max_length"),
    ]
    operations = [
        migrations.CreateModel(
            name="AudDAttempts",
            fields=[
                ("id", models.BigAutoField(primary_key=True, serialize=False, auto_created=True, verbose_name="ID")),
                ("attempted", models.PositiveIntegerField(default=0)),
            ],
        ),
        migrations.RunPython(seed, migrations.RunPython.noop),
    ]
