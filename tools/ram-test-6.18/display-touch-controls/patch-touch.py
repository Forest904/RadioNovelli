"""Allow the recovered vendor five-contact limit with the mainline FT6236 path."""
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
driver = root / "drivers/input/touchscreen/edt-ft5x06.c"
schema = root / "Documentation/devicetree/bindings/input/touchscreen/edt-ft5x06.yaml"

old_driver = """\ttsdata->max_support_points = chip_data->max_support_points;

\ttsdata->vcc = devm_regulator_get(&client->dev, \"vcc\");
"""
new_driver = """\ttsdata->max_support_points = chip_data->max_support_points;
	/*
	 * Some vendor FT5x06 descriptions used the protocol-compatible FT6236
	 * name together with an explicit contact count.  Honour that recovered
	 * hardware datum, but keep the ISR's fixed buffer bound of ten points.
	 */
	if (!device_property_read_u32(&client->dev,
				      \"focaltech,max-touch-number\", &val)) {
		if (!val || val > 10)
			return dev_err_probe(&client->dev, -EINVAL,
				\"invalid focaltech,max-touch-number %u\\n\", val);
		tsdata->max_support_points = val;
		dev_info(&client->dev, \"using vendor contact limit %u\\n\", val);
	}

	tsdata->vcc = devm_regulator_get(&client->dev, \"vcc\");
"""

old_schema = """  reset-gpios:
    maxItems: 1

  wake-gpios:
"""
new_schema = """  reset-gpios:
    maxItems: 1

  focaltech,max-touch-number:
    description: Contact count recovered from legacy FocalTech board data.
    $ref: /schemas/types.yaml#/definitions/uint32
    minimum: 1
    maximum: 10

  wake-gpios:
"""

driver_text = driver.read_text()
if new_driver not in driver_text:
    if old_driver not in driver_text:
        raise SystemExit("edt-ft5x06 driver anchor not found")
    driver.write_text(driver_text.replace(old_driver, new_driver, 1))

schema_text = schema.read_text()
if new_schema not in schema_text:
    if old_schema not in schema_text:
        raise SystemExit("edt-ft5x06 schema anchor not found")
    schema.write_text(schema_text.replace(old_schema, new_schema, 1))
