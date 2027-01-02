# Recessed objects in standalone maps

Use a Blender object brush for a stairwell, pit or sunken feature. Set the root object's numeric custom property `mte_floor_z` to the floor plane in Blender world units before export. A value of 0 uses the world XY plane. Leave the property absent to align the lowest vertex to the map surface as usual. The plane must intersect the mesh's vertical bounds. The maximum vertical span remains 24 tiles. Assign a solid footprint or a collision mask independently.

Make a matching opening in the painted ground. A solid floor drawn underneath the object hides the lower steps. On interior maps enable Indoor so the outdoor water surface does not run through the opening. Keep player movement and floor changes on their designated approach tiles. The signed height affects scenery only.

This property is available only for object brushes on standalone export. The 3DS cartridge workshop and terrain brushes retain their existing height rules. New signed brush files require the updated reader.
