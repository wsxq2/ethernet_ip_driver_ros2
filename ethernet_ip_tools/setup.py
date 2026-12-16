from setuptools import setup

package_name = "ethernet_ip_tools"

setup(
    name=package_name,
    version="0.0.1",
    packages=[package_name],
    data_files=[
        ("share/ament_index/resource_index/packages", ["resource/" + package_name]),
        ("share/" + package_name, ["package.xml"]),
    ],
    install_requires=["setuptools", "PyYAML", "eds-pie==1.2.0"],
    tests_require=["pytest"],
    entry_points={
        "console_scripts": ["eds_to_yaml = ethernet_ip_tools.eds_to_yaml:main"],
    },
    maintainer="wsxq2",
    maintainer_email="32768282+wsxq2@users.noreply.github.com",
    description="Offline conversion of CIP EDS files to device YAML.",
    license="MIT",
)
