params = {
	volume = { 5, unit = "ml", min = 1, max = 5 },
	label = "test",
}

function main()
	print(params.volume, params.label)
end
