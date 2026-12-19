from django.db import migrations, models
import django.db.models.deletion


class Migration(migrations.Migration):
    dependencies = [
        ("auth", "0012_alter_user_first_name_max_length"),
        ("radio", "0015_portal_and_audd"),
    ]
    operations = [
        migrations.CreateModel(
            name="OperatorPassword",
            fields=[
                ("user", models.OneToOneField(on_delete=django.db.models.deletion.CASCADE,
                                              primary_key=True, serialize=False, to="auth.user")),
                ("proof", models.CharField(max_length=64)),
            ],
        ),
    ]
